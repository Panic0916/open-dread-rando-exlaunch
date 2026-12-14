#pragma once

#include <lib/util/sys/rw_pages.hpp>
#include <lib/util/sys/mem_layout.hpp>
#include <lib/util/typed_storage.hpp>
#include <optional>

namespace exl::patch {

    namespace impl {
        inline util::TypedStorage<util::RwPages> s_Storage;

        inline const util::RwPages& GetRwPages() { return util::GetReference(s_Storage); }

        inline void InitPatcherImpl() {
            /* kaiHEN port: RwPages keeps a private copy of its range, and
             * main's .text+.rodata is ~20 MB, far more than the fake heap.
             * open-dread-rando never uses exl::patch (only hooks), so the
             * patcher is left unset. Do not use exl::patch in this build. */
        }
    };

    class PatcherImpl {
        protected:
        const util::RwPages& m_Pages;

        template<typename T>
        inline T& At(const uintptr_t offset) {
            /* Get address for the object. */
            uintptr_t start = RwFromAddr(offset);

            auto ptr = reinterpret_cast<T*>(start);
            return *ptr;
        }

        public:
        inline PatcherImpl() : m_Pages(impl::GetRwPages()) {}

        inline uintptr_t AddrFromRo(uintptr_t ro) const { return ro - m_Pages.GetRo(); }
        inline uintptr_t AddrFromRw(uintptr_t rw) const { return rw - m_Pages.GetRw(); }

        inline uintptr_t RoFromAddr(uintptr_t addr) const { return m_Pages.GetRo() + addr; }
        inline uintptr_t RwFromAddr(uintptr_t addr) const { return m_Pages.GetRw() + addr; }

        inline ptrdiff_t AddrFromRoPointer(void* ptr) const { return AddrFromRo(reinterpret_cast<uintptr_t>(ptr)); }
        inline ptrdiff_t AddrFromRwPointer(void* ptr) const { return AddrFromRw(reinterpret_cast<uintptr_t>(ptr)); }
    };
}