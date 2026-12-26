#ifndef FCN_LIB_TYPES_H
#define FCN_LIB_TYPES_H

#include <vector>
#include <string>

template<typename T>
using VecT = std::vector<T>;

template<typename T>
using MatT = std::vector<VecT<T>>;

using Vec = VecT<double>;
using Mat = MatT<double>;

using VecLD = VecT<long double>;
using MatLD = MatT<long double>;

using VecN = VecT<int>;
using VecStr = VecT<std::string>;
using MatStr = MatT<std::string>;

#endif