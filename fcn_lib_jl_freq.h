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
#include <random>
#include <stdexcept>
#include <vector>

#include "dataset_JL_centroidi_parametrici.hpp"
#include "fcn_lib_calc.h"
#include "fcn_lib_jl_k.h"

// Esperimento: distribuzione empirica delle distanze quadratiche, prima/dopo JL.
// Le frequenze sono conteggi di coppie NON ordinate (i < j), non densita'.
namespace jl_freq {

struct Params {
    int n = 160, d = 16000, seed_X = 42;
    unsigned seed_A = 70000;
    double delta = 0.05;
    std::array<double, 2> eps{0.30, 0.30};
    std::array<int, 2> k{0, 316}; // 0 = teorico
    int palette = 3; // 1 R-C, 2 G-M, 3 B-Y
    JLConfigCentroidi centroidi{JLScalaCentroidi::LeggeDiPotenza, 4.0, 1000, 0.5};
};

inline constexpr std::size_t projections = 2;

struct Pair {
    int i, j;
    bool intra;
    std::array<double, 3> dist2; // X, Y1, Y2
};

struct Stats {
    int k = 0;
    int k_teorico = 0;
    double max_distortion = 0.0;
    std::size_t violations = 0;
};

struct Result {
    std::vector<Pair> pairs;
    std::array<Stats, projections> stats;
    double q1 = 0.0, q3 = 0.0, width = 0.0, origin = 0.0;
    bool fd_fallback = false;
    Vec centers;
    std::array<Vec, 3> counts, intra, inter;
};

// Quantile empirico per interpolazione lineare (indice (N-1)*p, base zero).
inline double quantile_sorted(const Vec& x, double p) {
    if (x.empty()) throw std::invalid_argument("Campione vuoto");
    const double t = (x.size() - 1) * p;
    const auto i = static_cast<std::size_t>(t);
    return x[i] + (t - i) * (x[std::min(i + 1, x.size() - 1)] - x[i]);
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
    for (auto* group : {&r.counts, &r.intra, &r.inter})
        for (auto& f : *group) f.assign(bins, 0.0);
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
            ++(pair.intra ? r.intra : r.inter)[c][idx];
        }
    }
    const double n_intra = std::count_if(r.pairs.begin(), r.pairs.end(),
        [](const Pair& pair) { return pair.intra; });
    for (std::size_t c = 0; c < r.counts.size(); ++c) {
        if (std::accumulate(r.intra[c].begin(), r.intra[c].end(), 0.0) != n_intra ||
            std::accumulate(r.inter[c].begin(), r.inter[c].end(), 0.0) != double(r.pairs.size()) - n_intra)
            throw std::logic_error("Frequenze intra/inter non conservative");
        for (std::size_t i = 0; i < bins; ++i)
            if (r.counts[c][i] != r.intra[c][i] + r.inter[c][i])
                throw std::logic_error("Frequenze totali non conservative");
    }
}

inline Result compute(const Params& p, std::ostream& progress) {
    if (p.n < 4 || p.n % 2 || p.d < 2) throw std::invalid_argument("n/d non validi");
    if (p.palette < 1 || p.palette > 3) throw std::invalid_argument("Palette non valida");
    Result r;
    for (std::size_t c = 0; c < p.eps.size(); ++c) {
        auto& stat = r.stats[c];
        stat.k_teorico = k_guarantee(p.n, p.eps[c], p.delta);
        stat.k = p.k[c] == 0 ? stat.k_teorico : p.k[c];
        if (stat.k < 1 || stat.k >= p.d)
            throw std::invalid_argument("Il k effettivo deve essere minore di d");
    }
    const auto [X, labels] = genera_cluster(p.n, p.d, p.seed_X, p.centroidi);
    const Mat Xt = matrix_trasposta(X);
    r.pairs.reserve(std::size_t(p.n) * (p.n - 1) / 2);
    for (int i = 0; i < p.n; ++i)
        for (int j = i + 1; j < p.n; ++j) {
            const double x2 = vector_distanza2(X[i], X[j]);
            if (!(x2 > 0.0) || !std::isfinite(x2))
                throw std::runtime_error("Coppia coincidente o distanza non finita");
            r.pairs.push_back({i, j, labels[i] == labels[j], {x2, 0, 0}});
        }

    for (std::size_t c = 0; c < p.eps.size(); ++c) {
        auto& stat = r.stats[c];
        progress << "Proiezione eps=" << p.eps[c] << ", k=" << stat.k << "..." << std::endl;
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
            stat.violations += distortion > p.eps[c];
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
    out << "centro_scaglione;freq_X;freq_Y1;freq_Y2;intra_X;intra_Y1;intra_Y2;inter_X;inter_Y1;inter_Y2\n";
    for (std::size_t i = 0; i < r.centers.size(); ++i) {
        out << r.centers[i];
        for (const auto* group : {&r.counts, &r.intra, &r.inter})
            for (const auto& f : *group) out << ';' << static_cast<std::size_t>(f[i]);
        out << '\n';
    }
}

inline void write_pairs(std::ostream& out, const Result& r) {
    csv_setup(out);
    out << "i;j;intra;dist2_X;dist2_Y1;dist2_Y2\n";
    for (const auto& pair : r.pairs) {
        out << pair.i << ';' << pair.j << ';' << int(pair.intra);
        for (double v : pair.dist2) out << ';' << v;
        out << '\n';
    }
}

// Calcolo diagnostico della distanza nominale (nel modo Federico si
// ricostruiscono esattamente le prime 2*d estrazioni del generatore).
inline double centroid_distance(const Params& p) {
    if (p.centroidi.modo == JLScalaCentroidi::LeggeDiPotenza)
        return p.centroidi.distanza_ref *
            std::pow(double(p.d) / p.centroidi.d_ref, p.centroidi.alfa);
    std::mt19937 rng(p.seed_X);
    std::uniform_real_distribution<double> unif(-1.0, 1.0);
    long double sum = 0.0L;
    for (int j = 0; j < p.d; ++j) {
        const double a = unif(rng), b = unif(rng);
        const long double diff = static_cast<long double>(b) - a;
        sum += diff * diff;
    }
    return std::sqrt(static_cast<double>(sum));
}

inline void write_summary(std::ostream& out, const Params& p, const Result& r) {
    csv_setup(out);
    out << "n;d;seed_X;seed_A;delta;modo_centroidi;D_ref;d_ref;alfa;D_centroidi;"
           "palette;pannello;epsilon;k_richiesto;k_teorico;k_effettivo;"
           "coppie;max_distorsione;oltre_soglia;Q1_X;Q3_X;h;origine;scaglioni;fallback_FD\n";
    const bool controlled = p.centroidi.modo == JLScalaCentroidi::LeggeDiPotenza;
    for (std::size_t c = 0; c < p.eps.size(); ++c) {
        const auto& s = r.stats[c];
        out << p.n << ';' << p.d << ';' << p.seed_X << ';' << p.seed_A << ';'
            << p.delta << ';' << (controlled ? "LeggeDiPotenza" : "Federico") << ';';
        if (controlled)
            out << p.centroidi.distanza_ref << ';' << p.centroidi.d_ref << ';'
                << p.centroidi.alfa;
        else
            out << ";;";
        out << ';' << centroid_distance(p) << ';' << p.palette << ';' << c + 1
            << ';' << p.eps[c] << ';' << p.k[c] << ';' << s.k_teorico << ';' << s.k << ';'
            << r.pairs.size() << ';' << s.max_distortion << ';' << s.violations << ';'
            << r.q1 << ';' << r.q3 << ';' << r.width << ';' << r.origin << ';'
            << r.centers.size() << ';' << int(r.fd_fallback) << '\n';
    }
}

// I colori RGB sono complementari, componente per componente.
// Primari leggermente attenuati per la leggibilita' su fondo bianco.
using RGB = std::array<int, 3>;
inline RGB palette_intra(int palette) {
    RGB rgb{31,31,31};
    rgb.at(static_cast<std::size_t>(palette - 1)) = 224;
    return rgb;
}
inline RGB blend(int palette, double f) {
    const auto a = palette_intra(palette);
    RGB rgb{};
    for (std::size_t c = 0; c < rgb.size(); ++c)
        rgb[c] = static_cast<int>(std::lround((1-f)*a[c] + f*(255-a[c])));
    return rgb;
}

struct ColoredLine {
    RGB color;
    Vec x, y;
};

// Approssimazione cromatica per il backend Matplot++: interpola solo il
// colore e suddivide i segmenti misti. Le ordinate restano sul poligono
// lineare originale. Accorpa segmenti adiacenti dello stesso colore.
inline std::vector<ColoredLine> colored_polygon(const Result& r, std::size_t c, int palette) {
    Vec x = r.centers, y = r.counts.at(c);
    Vec f(y.size(), 0.0);
    for (std::size_t i = 0; i < f.size(); ++i)
        if (y[i] > 0) f[i] = r.inter.at(c)[i] / y[i];
    x.insert(x.begin(), x.front()-r.width); x.push_back(x.back()+r.width);
    y.insert(y.begin(), 0.0); y.push_back(0.0);
    f.insert(f.begin(), f.front()); f.push_back(f.back());
    std::vector<ColoredLine> lines;
    for (std::size_t i = 0; i+1 < x.size(); ++i) {
        if (y[i] == 0 && y[i+1] == 0) continue;
        const double l = y[i] > 0 ? f[i] : f[i+1];
        const double rgt = y[i+1] > 0 ? f[i+1] : f[i];
        const int steps = l == rgt ? 1 : 12;
        for (int j = 0; j < steps; ++j) {
            const double a = double(j)/steps, b = double(j+1)/steps;
            const auto rgb = blend(palette, l + (rgt-l)*(a+b)/2);
            const double xa = j == 0 ? x[i] : x[i]+a*(x[i+1]-x[i]);
            const double xb = j+1 == steps ? x[i+1] : x[i]+b*(x[i+1]-x[i]);
            const double ya = j == 0 ? y[i] : y[i]+a*(y[i+1]-y[i]);
            const double yb = j+1 == steps ? y[i+1] : y[i]+b*(y[i+1]-y[i]);
            if (lines.empty() || lines.back().color != rgb ||
                lines.back().x.back() != xa || lines.back().y.back() != ya)
                lines.push_back({rgb,{xa},{ya}});
            lines.back().x.push_back(xb);
            lines.back().y.push_back(yb);
        }
    }
    return lines;
}

} // namespace jl_freq
#endif
