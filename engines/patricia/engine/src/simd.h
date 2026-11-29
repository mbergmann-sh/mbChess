// SIMD code draws from both
// Altair(https://github.com/Alex2262/AltairChessEngine) and Midnight
// (https://github.com/archishou/MidnightChessEngine).

#pragma once

// mbChess: function templates instead of "auto" parameters (C++20), so that
// Apple clang 12 (Xcode 12, macOS Catalina) compiles the engine.

#include <cstddef>
#include <cstdint>
#include <memory>

// mbChess: std::assume_aligned is missing in the libc++ of Xcode 12 (Catalina)
template <std::size_t N, typename T> inline T *mbc_assume_aligned(T *p) {
#if defined(__cpp_lib_assume_aligned)
  return std::assume_aligned<N>(p);
#else
  return static_cast<T *>(__builtin_assume_aligned(p, N));
#endif
}

#if defined(__AVX512F__)
#include <immintrin.h>
constexpr size_t REGISTER_SIZE = 32;
#elif defined(__AVX2__)
#include <immintrin.h>
constexpr size_t REGISTER_SIZE = 16;

#else
constexpr size_t REGISTER_SIZE = 0;

#endif

template <typename T1> inline auto int16_load(T1 data) {

#if defined(__AVX512F__)
  return _mm512_load_si512(reinterpret_cast<const __m512i *>(data));
#elif defined(__AVX2__)
  return _mm256_load_si256(reinterpret_cast<const __m256i *>(data));
#else
  return 0;
#endif
}

template <typename T1> inline auto get_int16_vec(T1 data) {
#if defined(__AVX512F__)
  return _mm512_set1_epi16(data);
#elif defined(__AVX2__)
  return _mm256_set1_epi16(data);
#else
  return 0;
#endif
}

template <typename T1, typename T2, typename T3> inline auto vec_int16_clamp(T1 vec, T2 min_vec, T3 max_vec) {
#if defined(__AVX512F__)
  return _mm512_min_epi16(_mm512_max_epi16(vec, min_vec), max_vec);
  return vec;
#elif defined(__AVX2__)
  return _mm256_min_epi16(_mm256_max_epi16(vec, min_vec), max_vec);
#else
  return 0;
#endif
}

template <typename T1, typename T2> inline auto vec_int16_multiply(T1 vec1, T2 vec2) {
#if defined(__AVX512F__)
  return _mm512_mullo_epi16(vec1, vec2);
#elif defined(__AVX2__)
  return _mm256_mullo_epi16(vec1, vec2);
#else
  return 0;
#endif
}

auto inline vec_int32_zero() {
#if defined(__AVX512F__)
  return _mm512_setzero_si512();
#elif defined(__AVX2__)
  return _mm256_setzero_si256();
#else
  return 0;
#endif
}

template <typename T1, typename T2> inline auto vec_int32_add(T1 vec1, T2 vec2) {
#if defined(__AVX512F__)
  return _mm512_add_epi32(vec1, vec2);
#elif defined(__AVX2__)
  return _mm256_add_epi32(vec1, vec2);
#else
  return 0;
#endif
}

template <typename T1, typename T2> inline auto vec_int16_madd_int32(T1 vec1, T2 vec2) {
#if defined(__AVX512F__)
  return _mm512_madd_epi16(vec1, vec2);
#elif defined(__AVX2__)
  return _mm256_madd_epi16(vec1, vec2);
#else
  return 0;
#endif
}

template <typename T1> inline auto vec_int32_hadd(T1 vec) {
#if defined(__AVX512F__)
  auto low = _mm512_castsi512_si256(vec);
  auto high = _mm512_extracti32x8_epi32(vec, 1);
  auto sum8 = _mm256_add_epi32(low, high);
  auto sum4 = _mm256_hadd_epi32(sum8, sum8);
  auto sum2 = _mm256_hadd_epi32(sum4, sum4);

  auto lower_number = _mm256_castsi256_si128(sum2);
  auto higher_number = _mm256_extractf128_si256(sum2, 1);
  auto result = _mm_add_epi32(lower_number, higher_number);
  return _mm_extract_epi32(result, 0);

#elif defined(__AVX2__)
  auto sum_into_4 = _mm256_hadd_epi32(vec, vec);
  auto sum_into_2 = _mm256_hadd_epi32(sum_into_4, sum_into_4);

  auto lane_1 = _mm256_castsi256_si128(sum_into_2);
  auto lane_2 = _mm256_extractf128_si256(sum_into_2, 1);
  auto result = _mm_add_epi32(lane_1, lane_2);
  auto rel = _mm_extract_epi32(result, 0);

  return rel;
#else
  return 0;
#endif
}
