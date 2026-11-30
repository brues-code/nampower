#include "cdatastore.hpp"

#include "offsets.hpp"

namespace Nampower {
    namespace {
        template<typename T>
        using GetT = CDataStore *(__thiscall *)(CDataStore *store, T *out);

        template<typename T>
        using PutT = CDataStore *(__thiscall *)(CDataStore *store, T val);

        template<typename T>
        void Read(CDataStore *store, Offsets function, T &val) {
            reinterpret_cast<GetT<T>>(function)(store, &val);
        }

        template<typename T>
        void Write(CDataStore *store, Offsets function, T val) {
            reinterpret_cast<PutT<T>>(function)(store, val);
        }
    }

    CDataStore::CDataStore() : m_vtable(reinterpret_cast<const void *>(Offsets::CDataStoreVtable)), m_buffer(nullptr),
                               m_base(0), m_alloc(0), m_size(0), m_read(static_cast<unsigned int>(-1)) {
    }

    CDataStore::~CDataStore() {
        // a store that does not own its buffer has alloc -1
        if (m_alloc != static_cast<unsigned int>(-1)) {
            using InternalDestroyT = void (__thiscall *)(CDataStore *store, unsigned char **buffer, unsigned int *base,
                                                         unsigned int *alloc);
            reinterpret_cast<InternalDestroyT>(Offsets::CDataStore_InternalDestroy)(this, &m_buffer, &m_base,
                                                                                    &m_alloc);
        }
    }

    void CDataStore::Get(uint8_t &val) { Read(this, Offsets::CDataStore_GetUInt8, val); }
    void CDataStore::Get(uint16_t &val) { Read(this, Offsets::CDataStore_GetUInt16, val); }
    void CDataStore::Get(int16_t &val) { Read(this, Offsets::CDataStore_GetInt16, val); }
    void CDataStore::Get(uint32_t &val) { Read(this, Offsets::CDataStore_GetUInt32, val); }
    void CDataStore::Get(int32_t &val) { Read(this, Offsets::CDataStore_GetUInt32, val); }
    void CDataStore::Get(uint64_t &val) { Read(this, Offsets::CDataStore_GetGuid, val); }
    void CDataStore::Get(float &val) { Read(this, Offsets::CDataStore_GetFloat, val); }

    void CDataStore::Send() {
        Finalize();
        using ClientServicesSendT = void (__fastcall *)(CDataStore *message);
        reinterpret_cast<ClientServicesSendT>(Offsets::ClientServices_Send)(this);
    }

    void CDataStore::GetPackedGuid(uint64_t &val) {
        using GetPackGuidT = void (__fastcall *)(CDataStore *store, uint64_t *out);
        reinterpret_cast<GetPackGuidT>(Offsets::CDataStore_GetPackGuid)(this, &val);
    }

    void CDataStore::Put(uint8_t val) { Write(this, Offsets::CDataStore_PutInt8, val); }
    void CDataStore::Put(uint16_t val) { Write(this, Offsets::CDataStore_PutUInt16, val); }
    void CDataStore::Put(uint32_t val) { Write(this, Offsets::CDataStore_PutUInt32, val); }
    void CDataStore::Put(uint64_t val) { Write(this, Offsets::CDataStore_PutGuid, val); }
    void CDataStore::Put(float val) { Write(this, Offsets::CDataStore_PutFloat, val); }
}
