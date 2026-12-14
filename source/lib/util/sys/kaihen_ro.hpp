#pragma once

#include <common.hpp>

/* kaiHEN (Switch 2) backend for exlaunch's code writes.
 *
 * On Atmosphere, exlaunch maps a writable alias of code memory with
 * svcMapProcessMemory and its own process handle. A retail game's permissions
 * (main.npdm) do not allow those syscalls, and kaiHEN keeps the game's signed
 * main.npdm. kaiHEN's RO service (ldr:ro) has them instead, and offers
 * KaihenRoCommand_WriteCode (65018), which writes into the caller's own static
 * code. This module opens ldr:ro through the game SDK's SM client (as kaiHEN's
 * attach module does), attaches the process (65019) and sends WriteCode. */

namespace exl::util::kaihen {

    /* Opens and attaches the ldr:ro session if it is not open yet. */
    Result Initialize();

    /* Writes @p size bytes from @p data over the process's own code at
     * @p address, in as many requests as the limits need, then invalidates the
     * instruction cache for the range. */
    Result WriteCode(uintptr_t address, const void* data, size_t size);
}
