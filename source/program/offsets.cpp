#include "offsets.hpp"

#include <cstring>
#include "lib.hpp"
#include <nn.hpp>

namespace odr::offsets {

	static bool versionDetected = false;
	static GameVersion gameVersion = GameVersion::V1_0_0;

	namespace {
		/* First bytes of main's GNU build ID (also the names of the exefs IPS patches). */
		constexpr u8 BuildId_2_1_0[8] = {0x64, 0x67, 0x61, 0xf6, 0x43, 0xaf, 0xeb, 0xb3};
		constexpr u8 BuildId_1_0_0[8] = {0x49, 0x16, 0x1d, 0x9c, 0xcb, 0xc1, 0x5d, 0xf9};

		/* Finds main's NT_GNU_BUILD_ID note in its .rodata and returns the ID's first
		 * bytes, or nullptr. Nintendo's toolchain keeps it there; it is part of the code,
		 * so it is right however the game was started. */
		const u8* FindMainBuildId() {
			const auto& rodata = exl::util::GetMainModuleInfo().m_Rodata;
			static constexpr u8 Note[16] = {4, 0, 0, 0, 0x14, 0, 0, 0, 3, 0, 0, 0, 'G', 'N', 'U', 0};
			const u8* p = reinterpret_cast<const u8*>(rodata.m_Start);
			if (rodata.m_Size < sizeof(Note) + 20)
				return nullptr;
			const u8* end = p + rodata.m_Size - (sizeof(Note) + 20);
			/* The note sits at the end of .rodata; search backwards, 4-byte aligned. */
			for (const u8* q = end - (reinterpret_cast<uintptr_t>(end) & 3); q >= p; q -= 4) {
				if (std::memcmp(q, Note, sizeof(Note)) == 0)
					return q + sizeof(Note);
			}
			return nullptr;
		}
	}

	GameVersion GetGameVersion() {
		if (!versionDetected) {
			/* Prefer main's build ID. The display version belongs to the running title,
			 * which is another game's when Dread runs in place of a donor title
			 * (NX2 BreRun, nx2-flow): that made a 2.1.0 game use 1.0.0 hook offsets. */
			const u8* id = FindMainBuildId();
			if (id != nullptr && std::memcmp(id, BuildId_2_1_0, sizeof(BuildId_2_1_0)) == 0) {
				gameVersion = GameVersion::V2_1_0;
			} else if (id != nullptr && std::memcmp(id, BuildId_1_0_0, sizeof(BuildId_1_0_0)) == 0) {
				gameVersion = GameVersion::V1_0_0;
			} else {
				nn::oe::DisplayVersion dispVer;
				nn::oe::GetDisplayVersion(&dispVer);
				gameVersion = strcmp(dispVer.displayVersion, "2.1.0") == 0 ? GameVersion::V2_1_0 : GameVersion::V1_0_0;
			}
			versionDetected = true;
		}
		return gameVersion;
	}

	const char* GetGameVersionString() {
		const u8* id = FindMainBuildId();
		if (id != nullptr && std::memcmp(id, BuildId_2_1_0, sizeof(BuildId_2_1_0)) == 0)
			return "2.1.0";
		if (id != nullptr && std::memcmp(id, BuildId_1_0_0, sizeof(BuildId_1_0_0)) == 0)
			return "1.0.0";
		/* Unknown build (e.g. 2.0.0): report the display version as before. */
		static nn::oe::DisplayVersion dispVer;
		nn::oe::GetDisplayVersion(&dispVer);
		return dispVer.displayVersion;
	}

};
