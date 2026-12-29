#ifndef FCN_LIB_JL_FREQ_H
#define FCN_LIB_JL_FREQ_H

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <numeric>
#include <ostream>
#include <stdexcept>
#include <vector>

#include "dataset_JL_centroidi_parametrici.hpp"
#include "fcn_lib_calc.h"

// Esperimento: distribuzione empirica delle distanze quadratiche, prima/dopo JL.
// Le frequenze sono conteggi di coppie NON ordinate (i < j), non densita'.
namespace jl_freq {

struct Params {
    int n = 160, d = 16000, seed_X = 42;
    unsigned seed_A = 70000;
    double delta = 0.05;
    JLConfigCentroidi centroidi{JLScalaCentroidi::LeggeDiPotenza, 4.0, 1000, 0.5};
};

inline constexpr std::array<double, 3> eps{0.10, 0.30, 0.50};

struct Pair {
    int i, j;
    bool intra;
    std::array<double, 4> dist2; // X, Y_010, Y_030, Y_050
};

struct Stats {
    int k = 0;
    double max_distortion = 0.0;
    std::size_t violations = 0;
};

struct Result {
    std::vector<Pair> pairs;
    std::array<Stats, 3> stats;
    double q1 = 0.0, q3 = 0.0, width = 0.0, origin = 0.0;
    bool fd_fallback = false;
    Vec centers;
    std::array<Vec, 4> counts;
};

// Quantile empirico per interpolazione lineare (indice (N-1)*p, base zero).
inline double quantile_sorted(const Vec& x, double p) {
    if (x.empty()) throw std::invalid_argument("Campione vuoto");
    const double t = (x.size() - 1) * p;
    const auto i = static_cast<std::size_t>(t);
    return x[i] + (t - i) * (x[std::min(i + 1, x.size() - 1)] - x[i]);
}

inline int k_guarantee(int n, double e, double delta) {
    if (n < 2 || !(e > 0 && e < 1) || !(delta > 0 && delta < 1))
        throw std::invalid_argument("Parametri garanzia JL non validi");
    const double c = e*e/4.0 - e*e*e/6.0;
    const double k = std::ceil((std::log(double(n)) + std::log(double(n-1))
                                - std::log(delta)) / c);
    if (!std::isfinite(k) || k > std::numeric_limits<int>::max())
        throw std::overflow_error("Dimensione JL fuori intervallo");
    return static_cast<int>(k);
}

inline void frequencies(Result& r) {
    Vec baseline;
    baseline.reserve(r.pairs.size());
    if (r.pairs.empty()) throw std::invalid_argument("Nessuna coppia");
    double lo = std::numeric_limits<double>::infinity(), hi = 0.0;
    for (const auto& pair : r.pairs) {
        baseline.push_back(pair.dist2[0]);
        for (double v : pair.dist2) {
            if (!std::isfinite(v) || v < 0)
                throw std::runtime_error("Distanza quadratica non valida");
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
    }
    std::sort(baseline.begin(), baseline.end());
    r.q1 = quantile_sorted(baseline, 0.25);
    r.q3 = quantile_sorted(baseline, 0.75);
    // Freedman-Diaconis: larghezza determinata SOLO dal campione originario.
    r.width = 2.0 * (r.q3 - r.q1) / std::cbrt(double(baseline.size()));
    r.fd_fallback = !(r.width > 0.0);
    if (r.fd_fallback) {
        // Caso degenere: IQR nullo, fallback Sturges sull'intervallo comune.
        const double bins = std::ceil(1.0 + std::log2(double(baseline.size())));
        r.width = hi > lo ? (hi - lo) / bins : 1.0;
    }
    // Griglia ancorata al minimo di X; estesa a entrambi i lati senza cambiare h.
    r.origin = baseline.front() +
        std::floor((lo - baseline.front()) / r.width) * r.width;
    const double span = (hi - r.origin) / r.width;
    if (!std::isfinite(span) || span < 0 || span > 1000000)
        throw std::runtime_error("Scaglionamento fuori intervallo");
    const std::size_t bins = static_cast<std::size_t>(std::floor(span)) + 1;
    r.centers.resize(bins);
    for (auto& f : r.counts) f.assign(bins, 0.0);
    for (std::size_t i = 0; i < bins; ++i)
        r.centers[i] = r.origin + (double(i) + 0.5) * r.width;
    for (const auto& pair : r.pairs) {
        for (std::size_t c = 0; c < pair.dist2.size(); ++c) {
            // Intervalli [a,b); l'ultimo comprende eventuali arrotondamenti
            // del massimo sul bordo. Il clamp tratta solo errori sul bordo.
            const double b = std::floor((pair.dist2[c] - r.origin) / r.width);
            const auto idx = static_cast<std::size_t>(
                std::clamp(b, 0.0, double(bins - 1)));
            ++r.counts[c][idx];
        }
    }
    for (const auto& f : r.counts)
        if (std::accumulate(f.begin(), f.end(), 0.0) != double(r.pairs.size()))
            throw std::logic_error("Frequenze non conservative");
}

inline Result compute(const Params& p, std::ostream& progress) {
    if (p.n < 2 || p.d <= 0) throw std::invalid_argument("n/d non validi");
    Result r;
    for (std::size_t c = 0; c < eps.size(); ++c) {
        r.stats[c].k = k_guarantee(p.n, eps[c], p.delta);
        if (r.stats[c].k > p.d)
            throw std::invalid_argument("Il k di garanzia eccede d");
    }
    const auto [X, labels] = genera_cluster(p.n, p.d, p.seed_X, p.centroidi);
    const Mat Xt = matrix_trasposta(X);
    r.pairs.reserve(std::size_t(p.n) * (p.n - 1) / 2);
    for (int i = 0; i < p.n; ++i)
        for (int j = i + 1; j < p.n; ++j) {
            const double x2 = vector_distanza2(X[i], X[j]);
            if (!(x2 > 0.0) || !std::isfinite(x2))
                throw std::runtime_error("Coppia coincidente o distanza non finita");
            r.pairs.push_back({i, j, labels[i] == labels[j], {x2, 0, 0, 0}});
        }

    for (std::size_t c = 0; c < eps.size(); ++c) {
        auto& stat = r.stats[c];
        progress << "Proiezione eps=" << eps[c] << ", k=" << stat.k << "..." << std::endl;
        // A*Xt, poi trasposta del SOLO risultato: evita una copia d*k di A.
        // Stesso seed per ogni k: righe gaussiane comuni a scala 1/sqrt(k).
        const Mat Y = [&] {
            const Mat A = matrix_random_jl(stat.k, p.d,
                JLMatrixDistribution::Gaussian, p.seed_A);
            return matrix_trasposta(matrix_prodotto_matrix(A, Xt));
        }();
        for (auto& pair : r.pairs) {
            const double y2 = vector_distanza2(Y[pair.i], Y[pair.j]);
            if (!std::isfinite(y2))
                throw std::runtime_error("Distanza proiettata non finita");
            pair.dist2[c+1] = y2;
            const double distortion = std::abs(y2 / pair.dist2[0] - 1.0);
            stat.max_distortion = std::max(stat.max_distortion, distortion);
            stat.violations += distortion > eps[c];
        }
        progress << "  Max |R-1|=" << stat.max_distortion
                 << ", oltre soglia: " << stat.violations << '/' << r.pairs.size()
                 << std::endl;
    }
    frequencies(r);
    return r;
}

inline void csv_setup(std::ostream& out) {
    out.imbue(std::locale::classic());
    out << std::defaultfloat << std::setprecision(17);
}

inline void write_frequencies(std::ostream& out, const Result& r) {
    csv_setup(out);
    out << "centro_scaglione;freq_X;freq_Y_010;freq_Y_030;freq_Y_050\n";
    for (std::size_t i = 0; i < r.centers.size(); ++i) {
        out << r.centers[i];
        for (const auto& f : r.counts) out << ';' << static_cast<std::size_t>(f[i]);
        out << '\n';
    }
}

inline void write_pairs(std::ostream& out, const Result& r) {
    csv_setup(out);
    out << "i;j;intra;dist2_X;dist2_Y_010;dist2_Y_030;dist2_Y_050\n";
    for (const auto& pair : r.pairs) {
        out << pair.i << ';' << pair.j << ';' << int(pair.intra);
        for (double v : pair.dist2) out << ';' << v;
        out << '\n';
    }
}

inline void write_summary(std::ostream& out, const Params& p, const Result& r) {
    csv_setup(out);
    out << "n;d;seed_X;seed_A;delta;D_ref;d_ref;alfa;D_target;epsilon;k;"
           "coppie;max_distorsione;oltre_soglia;Q1_X;Q3_X;h;origine;scaglioni;fallback_FD\n";
    const double D = p.centroidi.distanza_ref *
        std::pow(double(p.d) / p.centroidi.d_ref, p.centroidi.alfa);
    for (std::size_t c = 0; c < eps.size(); ++c) {
        const auto& s = r.stats[c];
        out << p.n << ';' << p.d << ';' << p.seed_X << ';' << p.seed_A << ';'
            << p.delta << ';' << p.centroidi.distanza_ref << ';' << p.centroidi.d_ref << ';'
            << p.centroidi.alfa << ';' << D << ';' << eps[c] << ';' << s.k << ';'
            << r.pairs.size() << ';' << s.max_distortion << ';' << s.violations << ';'
            << r.q1 << ';' << r.q3 << ';' << r.width << ';' << r.origin << ';'
            << r.centers.size() << ';' << int(r.fd_fallback) << '\n';
    }
}

} // namespace jl_freq
#endif
