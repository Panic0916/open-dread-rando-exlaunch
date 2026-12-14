#include "kaihen_ro.hpp"

#include <cstring>

/* The game SDK's SM client. The game already holds the process's one sm:
 * connection, so ldr:ro is opened through it. rtld binds these from the
 * game's sdk module (Dread 2.1.0's sdk exports all three). */
/* Not weak: this module links with -z nodynamic-undefined-weak, which would
 * resolve weak imports to null instead of letting rtld bind them. */
extern "C" {
    Result kaihenNnSmInitialize(void) __asm__("_ZN2nn2sm10InitializeEv");
    void kaihenNnSmFinalize(void) __asm__("_ZN2nn2sm8FinalizeEv");
    Result kaihenNnSmGetServiceHandle(Handle* out, const char* name, size_t length)
        __asm__("_ZN2nn2sm16GetServiceHandleEPNS_3svc6HandleEPKcm");
}

namespace exl::util::kaihen {

    namespace {
        /* kaiHEN's private ldr:ro commands (libkaihen/include/kaihen/protocol.h). */
        constexpr u32 CommandWriteCode = 65018;
        constexpr u32 CommandAttachProcess = 65019;

        /* Limits of one WriteCode request. */
        constexpr size_t MaxRanges = 64;
        constexpr size_t MaxRangeSize = 0x1000;
        constexpr size_t MaxPayload = 0x10000;

        constexpr u32 CmifInMagic = 0x49434653;  /* "SFCI" */
        constexpr u32 CmifOutMagic = 0x4F434653; /* "SFCO" */
        constexpr u32 CmifTypeRequest = 4;
        constexpr Handle CurrentProcessHandle = 0xFFFF8001;

        struct CodeWriteRange {
            u64 address;
            u32 size;
            u32 flags;
        };
        static_assert(sizeof(CodeWriteRange) == 16);

        Handle s_Session = INVALID_HANDLE;

        /* Staging for one request: the range table and the bytes. */
        CodeWriteRange s_Ranges[MaxRanges];
        alignas(0x10) u8 s_Payload[MaxPayload];

        struct Request {
            u32 command;
            bool copy_self;              /* Copy CUR_PROCESS_HANDLE (AttachProcess). */
            u64 arg;                     /* Argument after the PID placeholder (WriteCode: count). */
            bool has_arg;
            const void* buf0; size_t buf0_size; /* Type-A send buffers (WriteCode). */
            const void* buf1; size_t buf1_size;
        };

        void PutBuffer(u32*& w, const void* addr, size_t size) {
            const u64 a = reinterpret_cast<u64>(addr);
            const u64 s = size;
            w[0] = static_cast<u32>(s);
            w[1] = static_cast<u32>(a);
            w[2] = 0u /* mode Normal */
                 | (static_cast<u32>((a >> 36) & 0x3FFFFF) << 2)
                 | (static_cast<u32>((s >> 32) & 0xF) << 24)
                 | (static_cast<u32>((a >> 32) & 0xF) << 28);
            w += 3;
        }

        /* Builds a CMIF request with send-PID in the thread's message buffer,
         * sends it, and returns the CMIF result. */
        Result Send(const Request& r) {
            u8* base = static_cast<u8*>(armGetTls());
            std::memset(base, 0, 0x100);
            u32* w = reinterpret_cast<u32*>(base);

            const u32 num_send_buffers = r.buf0 ? 2u : 0u;
            const size_t payload = sizeof(u64) + (r.has_arg ? sizeof(u64) : 0); /* PID placeholder (+ arg). */
            const u32 num_data_words = static_cast<u32>((0x10 + 0x10 + payload) / 4);

            w[0] = CmifTypeRequest | (num_send_buffers << 20);
            w[1] = num_data_words | (1u << 31); /* has special header */
            w[2] = 1u /* send pid */ | ((r.copy_self ? 1u : 0u) << 1);
            w += 3;
            w += 2; /* PID placeholder, the kernel fills it. */
            if (r.copy_self)
                *w++ = CurrentProcessHandle;
            if (r.buf0) {
                PutBuffer(w, r.buf0, r.buf0_size);
                PutBuffer(w, r.buf1, r.buf1_size);
            }

            /* Data words: the CMIF header is aligned to 16 bytes from the
             * message start. */
            uintptr_t data = reinterpret_cast<uintptr_t>(w);
            data = (data + 0xF) & ~uintptr_t(0xF);
            u32* h = reinterpret_cast<u32*>(data);
            h[0] = CmifInMagic;
            h[1] = 0; /* version */
            h[2] = r.command;
            h[3] = 0; /* token */
            u64* args = reinterpret_cast<u64*>(h + 4);
            args[0] = 0; /* PID placeholder in the raw data, as kaiHEN's RO expects. */
            if (r.has_arg)
                args[1] = r.arg;

            Result rc = svcSendSyncRequest(s_Session);
            if (R_FAILED(rc))
                return rc;

            /* Parse the reply. */
            u32* rw = reinterpret_cast<u32*>(base);
            const bool special = rw[1] >> 31;
            u32* p = rw + 2;
            if (special) {
                const u32 sh = *p++;
                if (sh & 1)
                    p += 2;
                p += (sh >> 1) & 0xF;
                p += (sh >> 5) & 0xF;
            }
            uintptr_t odata = (reinterpret_cast<uintptr_t>(p) + 0xF) & ~uintptr_t(0xF);
            const u32* oh = reinterpret_cast<const u32*>(odata);
            if (oh[0] != CmifOutMagic)
                return MAKERESULT(Module_Libnx, LibnxError_BadInput);
            return oh[2];
        }

        Result OpenRo(Handle* out) {
            Result rc = kaihenNnSmInitialize();
            if (R_FAILED(rc))
                return rc;
            static const char Name[] = "ldr:ro";
            rc = kaihenNnSmGetServiceHandle(out, Name, sizeof(Name) - 1);
            kaihenNnSmFinalize();
            return rc;
        }
    }

    Result Initialize() {
        if (s_Session != INVALID_HANDLE)
            return result::Success;

        Handle session = INVALID_HANDLE;
        Result rc = OpenRo(&session);
        if (R_FAILED(rc))
            return rc;
        s_Session = session;

        Request r = {};
        r.command = CommandAttachProcess;
        r.copy_self = true;
        rc = Send(r);
        if (R_FAILED(rc)) {
            svcCloseHandle(s_Session);
            s_Session = INVALID_HANDLE;
        }
        return rc;
    }

    Result WriteCode(uintptr_t address, const void* data, size_t size) {
        R_TRY(Initialize());

        const u8* src = static_cast<const u8*>(data);
        size_t done = 0;
        while (done < size) {
            size_t count = 0;
            size_t used = 0;
            /* Fill one request: ranges never cross a page, so each stays inside
             * one memory region. */
            while (done < size && count < MaxRanges) {
                const uintptr_t at = address + done;
                size_t chunk = MaxRangeSize - (at & (MaxRangeSize - 1));
                if (chunk > size - done) chunk = size - done;
                if (chunk > MaxPayload - used) chunk = MaxPayload - used;
                if (chunk == 0) break;
                s_Ranges[count] = { at, static_cast<u32>(chunk), 0 };
                std::memcpy(s_Payload + used, src + done, chunk);
                count++;
                used += chunk;
                done += chunk;
            }

            Request r = {};
            r.command = CommandWriteCode;
            r.has_arg = true;
            r.arg = count;
            r.buf0 = s_Ranges;
            r.buf0_size = count * sizeof(CodeWriteRange);
            r.buf1 = s_Payload;
            r.buf1_size = used;
            R_TRY(Send(r));
        }

        /* RO cleaned the data cache through its own view; drop stale
         * instructions on this side. */
        armICacheInvalidate(reinterpret_cast<void*>(address), size);
        return result::Success;
    }
}
