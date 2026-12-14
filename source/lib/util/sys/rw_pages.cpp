#include "rw_pages.hpp"

#include "lib/util/sys/kaihen_ro.hpp"
#include <cstring>
#include <cstdlib>

/* kaiHEN port.
 *
 * Upstream maps a second, writable view of the code pages with
 * svcMapProcessMemory, so writes through GetRw() land in the code at once.
 * A retail game may not use that syscall under kaiHEN, so instead:
 *   - GetRw() points at a private copy of the range ("shadow"),
 *   - Flush() sends the copy to kaiHEN's RO with WriteCode, which writes it
 *     into the code and keeps caches coherent,
 *   - the destructor flushes too, so short-lived RwPages (hook sites) commit
 *     when they go out of scope, as before.
 * Every user of RwPages in this mod writes through GetRw() and then flushes or
 * destroys the object, so the behavior is the same, only delayed to the flush. */

namespace exl::util {

    RwPages::RwPages(uintptr_t ro, size_t size) {
        m_Claim = {
            .m_Ro = ro,
            .m_Size = size,
        };

        void* shadow = std::malloc(size);
        EXL_ASSERT(shadow != nullptr);
        std::memcpy(shadow, reinterpret_cast<const void*>(ro), size);
        m_Claim.m_Rw = reinterpret_cast<uintptr_t>(shadow);
        m_Claim.m_RwReserve = nullptr;

        /* Open the RO session early, so a missing kaiHEN shows at once. */
        R_ABORT_UNLESS(kaihen::Initialize());
    }

    void RwPages::Flush() {
        const auto& claim = GetClaim();
        if (!claim.m_Rw || !claim.m_Size)
            return;
        /* Only send what changed: hook pools are written a little at a time. */
        const u8* ro = reinterpret_cast<const u8*>(claim.m_Ro);
        const u8* rw = reinterpret_cast<const u8*>(claim.m_Rw);
        size_t i = 0;
        while (i < claim.m_Size) {
            if (ro[i] == rw[i]) { i++; continue; }
            size_t start = i & ~size_t(3);
            size_t end = i;
            /* Extend the run, tolerating short equal gaps so one request
             * covers a whole patch. */
            size_t same = 0;
            while (end < claim.m_Size && same < 16) {
                if (ro[end] == rw[end]) same++; else same = 0;
                end++;
            }
            end -= same;
            end = (end + 3) & ~size_t(3);
            if (end > claim.m_Size) end = claim.m_Size;
            R_ABORT_UNLESS(kaihen::WriteCode(claim.m_Ro + start, rw + start, end - start));
            i = end;
        }
    }

    RwPages::~RwPages() {
        if (!m_Owner) return;
        Flush();
        std::free(reinterpret_cast<void*>(m_Claim.m_Rw));
    }
};
