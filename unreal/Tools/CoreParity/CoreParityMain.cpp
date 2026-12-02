// Standalone runner for the Unreal C++ core parity checks. Compiles the engine-independent sources
// without Unreal so the shared fixtures can be replayed in seconds:
//   powershell -File unreal/Tools/CoreParity/run_core_parity.ps1
// The Unreal automation tests (Gearbound.Core.*) run the same checks inside the editor.
#include "GearboundCore/ParityChecks.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

int main(int argc, char** argv)
{
	namespace fs = std::filesystem;
	fs::path shared;
	if (argc > 1) shared = argv[1];
	else
	{
		for (fs::path dir = fs::current_path(); !dir.empty(); dir = dir.parent_path())
		{
			if (fs::is_directory(dir / "shared" / "test-fixtures")) { shared = dir / "shared"; break; }
			if (dir == dir.parent_path()) break;
		}
	}
	if (shared.empty() || !fs::is_directory(shared))
	{
		std::fprintf(stderr, "Could not find the repository's shared/ folder; pass it as the first argument.\n");
		return 2;
	}

	const gearbound::core::SharedFileReader read = [&shared](const std::string& relative, std::string& text)
	{
		std::ifstream file(shared / relative, std::ios::binary);
		if (!file) return false;
		std::ostringstream buffer;
		buffer << file.rdbuf();
		text = buffer.str();
		return true;
	};

	int failed = 0;
	for (const auto& check : gearbound::core::AllParityChecks())
	{
		gearbound::core::ParityReport report;
		check.run(read, report);
		std::printf("%-18s %s (%d checks)\n", check.name, report.Passed() ? "PASS" : "FAIL", report.checks);
		for (const auto& failure : report.failures) std::printf("    - %s\n", failure.c_str());
		if (!report.Passed()) ++failed;
	}
	std::printf("%s\n", failed == 0 ? "All core parity checks passed." : "Core parity checks failed.");
	return failed == 0 ? 0 : 1;
}
