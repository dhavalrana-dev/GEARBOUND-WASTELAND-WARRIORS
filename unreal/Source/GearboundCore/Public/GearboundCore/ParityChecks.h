// Engine-independent parity checks against the shared fixtures, ported from the Unity EditMode tests
// (SharedRulesTests.cs, GearNetworkTests.cs). The Unreal automation tests and the standalone runner in
// unreal/Tools/CoreParity both call these, so the two can never disagree about what is checked.
#pragma once

#include "GearboundCore/Export.h"

#include <functional>
#include <string>
#include <vector>

namespace gearbound::core
{
	/// Reads a file under the repository's shared/ folder, e.g. "test-fixtures/random_vectors.json".
	using SharedFileReader = std::function<bool(const std::string& relativePath, std::string& text)>;

	struct GEARBOUNDCORE_API ParityReport
	{
		int checks = 0;
		std::vector<std::string> failures;

		void Expect(bool condition, const std::string& what)
		{
			++checks;
			if (!condition) failures.push_back(what);
		}
		bool Passed() const { return failures.empty(); }
	};

	struct GEARBOUNDCORE_API ParityCheck
	{
		const char* name;
		void (*run)(const SharedFileReader& read, ParityReport& report);
	};

	/// Every check, in a stable order: random vectors, JSON strictness, gear network rules, wave schedules,
	/// shared wave one outcomes, combat traces, shop rolls, workshop cases, reward transactions, ad policy, save migration, progression cases, lane projection cases, UI tokens, campaign save slots and mission checkpoints.
	GEARBOUNDCORE_API const std::vector<ParityCheck>& AllParityChecks();
}
