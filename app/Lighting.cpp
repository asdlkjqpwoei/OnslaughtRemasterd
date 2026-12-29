#include "Lighting.h"

#include <algorithm>
#include <cmath>

#if defined(_M_X64) && !defined(_M_ARM64EC)
#include <windows.h>
#include <intrin.h>
#include <immintrin.h>

static bool CanShadeBlocks()
{
	// Check OS support as well as FMA, which has its own CPUID flag.
	int Cpu[4]{};
	__cpuid(Cpu, 1);
	return IsProcessorFeaturePresent(PF_AVX2_INSTRUCTIONS_AVAILABLE) && (Cpu[2] & (1 << 12)) != 0;
}

// The inputs are bytes, and T is clamped to [0, 1]. Match std::lerp's rounding
// before truncation, including the separate product when the endpoint is zero.
static __m128i ShadeChannel(__m256d T, double A, double B)
{
	if (B == 0)
	{
		return _mm256_cvttpd_epi32(_mm256_mul_pd(_mm256_sub_pd(_mm256_set1_pd(1), T), _mm256_set1_pd(A)));
	}

	return _mm256_cvttpd_epi32(_mm256_fmadd_pd(T, _mm256_set1_pd(B - A), _mm256_set1_pd(A)));
}

// Isolate all AVX instructions from the baseline x64 path.
__declspec(noinline) static void ShadeBlocks(
	ImDrawVert* Vertices, int Count, ImVec2 Center, double Span, int Light, int Dark)
{
	const double R = (Light >> 16) & 255;
	const double G = (Light >> 8) & 255;
	const double B = Light & 255;
	const double EndR = (Dark >> 16) & 255;
	const double EndG = (Dark >> 8) & 255;
	const double EndB = Dark & 255;

	for (int Index = 0; Index < Count; Index += 4)
	{
		ImDrawVert* V = Vertices + Index;
		const __m128 X = _mm_setr_ps(V[0].pos.x, V[1].pos.x, V[2].pos.x, V[3].pos.x);
		const __m128 Y = _mm_setr_ps(V[0].pos.y, V[1].pos.y, V[2].pos.y, V[3].pos.y);
		const __m256d Dx = _mm256_cvtps_pd(_mm_sub_ps(X, _mm_set1_ps(Center.x)));
		const __m256d Dy = _mm256_cvtps_pd(_mm_sub_ps(Y, _mm_set1_ps(Center.y)));
		const __m256d Offset =
			_mm256_add_pd(_mm256_mul_pd(Dx, _mm256_set1_pd(0.55)), _mm256_mul_pd(Dy, _mm256_set1_pd(0.84)));
		const __m256d Amount = _mm256_add_pd(_mm256_set1_pd(0.5), _mm256_div_pd(Offset, _mm256_set1_pd(Span)));
		const __m256d T = _mm256_max_pd(_mm256_setzero_pd(), _mm256_min_pd(Amount, _mm256_set1_pd(1)));
		const __m128i Red = ShadeChannel(T, R, EndR);
		const __m128i Green = ShadeChannel(T, G, EndG);
		const __m128i Blue = ShadeChannel(T, B, EndB);
		const __m128i Colors = _mm_or_si128(_mm_slli_epi32(Red, IM_COL32_R_SHIFT),
			_mm_or_si128(_mm_slli_epi32(Green, IM_COL32_G_SHIFT), _mm_slli_epi32(Blue, IM_COL32_B_SHIFT)));
		V[0].col = (V[0].col & IM_COL32_A_MASK) | _mm_extract_epi32(Colors, 0);
		V[1].col = (V[1].col & IM_COL32_A_MASK) | _mm_extract_epi32(Colors, 1);
		V[2].col = (V[2].col & IM_COL32_A_MASK) | _mm_extract_epi32(Colors, 2);
		V[3].col = (V[3].col & IM_COL32_A_MASK) | _mm_extract_epi32(Colors, 3);
	}
}
#endif

void ShadeFace(ImDrawList* Canvas, double Scale, int First, ImVec2 Center, double Radius, int Light, int Dark)
{
	const int Count = Canvas->VtxBuffer.Size - First;

	if (Light == Dark || Count <= 0)
	{
		return;
	}

	const double Span = 1.86 * Radius * Scale;

#if defined(_M_X64) && !defined(_M_ARM64EC)
	static const bool UseBlocks = CanShadeBlocks();

	if (UseBlocks && Count >= 4)
	{
		const int Batch = Count - Count % 4;
		ShadeBlocks(Canvas->VtxBuffer.Data + First, Batch, Center, Span, Light, Dark);

		if (Batch == Count)
		{
			return;
		}

		First += Batch;
	}
#endif

	const double R = (Light >> 16) & 255;
	const double G = (Light >> 8) & 255;
	const double B = Light & 255;
	const double EndR = (Dark >> 16) & 255;
	const double EndG = (Dark >> 8) & 255;
	const double EndB = Dark & 255;

	for (int Index = First; Index < Canvas->VtxBuffer.Size; ++Index)
	{
		ImDrawVert& V = Canvas->VtxBuffer[Index];
		const double Amount =
			std::clamp(0.5 + (0.55 * (V.pos.x - Center.x) + 0.84 * (V.pos.y - Center.y)) / Span, 0.0, 1.0);
		const int Red = static_cast<int>(EndR == 0 ? (1 - Amount) * R : std::fma(Amount, EndR - R, R));
		const int Green = static_cast<int>(EndG == 0 ? (1 - Amount) * G : std::fma(Amount, EndG - G, G));
		const int Blue = static_cast<int>(EndB == 0 ? (1 - Amount) * B : std::fma(Amount, EndB - B, B));
		V.col = (V.col & IM_COL32_A_MASK) | IM_COL32(Red, Green, Blue, 0);
	}
}
