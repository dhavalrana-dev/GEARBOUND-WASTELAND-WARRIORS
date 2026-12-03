// Shared xorshift32-v1 generator, ported from unity/Assets/Game/Core/SeededRandom.cs.
// Verified against shared/test-fixtures/random_vectors.json.
#pragma once

#include "GearboundCore/Export.h"

#include <cstdint>
#include <string_view>

namespace gearbound::core
{
	/// Shifts are 13/17/5, a zero seed is replaced by ZeroSeedReplacement, and every call consumes exactly one draw.
	class GEARBOUNDCORE_API SeededRandom
	{
	public:
		static constexpr uint32_t ZeroSeedReplacement = 0x9E3779B9u;

		explicit SeededRandom(uint32_t seed = 1u) : state(seed == 0 ? ZeroSeedReplacement : seed) {}

		/// Resumes a saved generator. A zero state can never occur in xorshift32, so it is refused.
		static bool FromState(uint32_t savedState, int savedDraws, SeededRandom& out)
		{
			if (savedState == 0 || savedDraws < 0) return false;
			out = SeededRandom(savedState);
			out.draws = savedDraws;
			return true;
		}

		uint32_t State() const { return state; }
		int Draws() const { return draws; }

		uint32_t NextUint()
		{
			uint32_t x = state;
			x ^= x << 13;
			x ^= x >> 17;
			x ^= x << 5;
			state = x;
			++draws;
			return x;
		}

		/// Multiply-shift mapping into [0, exclusiveMax). One draw, no rejection loop. exclusiveMax must be at least 1.
		int NextInt(int exclusiveMax)
		{
			return static_cast<int>((static_cast<uint64_t>(NextUint()) * static_cast<uint64_t>(exclusiveMax)) >> 32);
		}

		/// murmur3 fmix32 finalizer: the shared seed-derivation rule (Dart mixSeed32).
		static constexpr uint32_t MixSeed32(uint32_t seed)
		{
			uint32_t h = seed;
			h ^= h >> 16;
			h *= 0x85EBCA6Bu;
			h ^= h >> 13;
			h *= 0xC2B2AE35u;
			h ^= h >> 16;
			return h;
		}

		/// Stable seed for a persistent ID: FNV-1a over the UTF-8 bytes, then MixSeed32.
		static uint32_t SeedFromStableId(std::string_view id)
		{
			uint32_t hash = 0x811C9DC5u;
			for (const char c : id)
			{
				hash ^= static_cast<uint8_t>(c);
				hash *= 0x01000193u;
			}
			return MixSeed32(hash);
		}

	private:
		uint32_t state;
		int draws = 0;
	};
}
