#ifndef FCN_LIB_JL_K_H
#define FCN_LIB_JL_K_H
#include <cmath>
#include <limits>
#include <stdexcept>

namespace jl_freq {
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
} // namespace jl_freq
#endif
