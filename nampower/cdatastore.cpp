#include "cdatastore.hpp"

#include <memory.h>
#include <cstring>

namespace Nampower {

    void CDataStore::InternalInitialize(unsigned char *&data, unsigned int &base, unsigned int &alloc) {
    }

    void CDataStore::InternalDestroy(unsigned char *&data, unsigned int &base, unsigned int &alloc) {
        if (alloc != (unsigned int) -1 && alloc && data) {
            delete[] data;
        }
        data = 0;
        base = 0;
        alloc = 0;
    }

    int CDataStore::InternalFetchRead(unsigned int pos, unsigned int bytes, unsigned char *&data, unsigned int &base,
                                      unsigned int &alloc) {
        return 1;
    }

    int CDataStore::InternalFetchWrite(unsigned int pos, unsigned int bytes, unsigned char *&data, unsigned int &base,
                                       unsigned int &alloc) {
        alloc = (pos + bytes + 255) & 0xFFFFFF00;
        unsigned char *newData = new unsigned char[alloc];
        memcpy(newData, data, pos);
        delete[] data;
        data = newData;
        return 1;
    }

    void CDataStore::Reset() {
        if (m_alloc == -1) {
            m_buffer = 0;
            m_alloc = 0;
        }
        m_size = 0;
        m_read = -1;
    }


    int CDataStore::IsRead() {
        return (m_read != (unsigned int) -1);
    }

    void CDataStore::Finalize() {
        m_read = 0;
    }

    void CDataStore::GetBufferParams(const void **data, unsigned int *size, unsigned int *alloc) {
        if (data != 0) {
            *data = m_buffer;
        }
        if (size != 0) {
            *size = m_size;
        }
        if (alloc != 0) {
            *alloc = m_alloc;
        }
    }

    void CDataStore::DetachBuffer(void **buffer, unsigned int *size, unsigned int *alloc) {
        if (buffer) {
            *buffer = m_buffer;
        }
        if (size) {
            *size = m_size;
        }
        if (alloc) {
            *alloc = m_alloc;
        }
        m_buffer = 0;
        m_alloc = 0;

        Reset();
    }

    void CDataStore::Initialize() {
        if ((int) m_alloc != -1) {
            InternalInitialize(m_buffer, m_base, m_alloc);
        }
    }

    void CDataStore::Destroy() {
        if ((int) m_alloc != -1) {
            InternalDestroy(m_buffer, m_base, m_alloc);
        }
    }

    bool CDataStore::AssertFetchWrite(unsigned int pos, unsigned int bytes) {
        if (!InternalFetchWrite(pos, bytes, m_buffer, m_base, m_alloc)) {
            return false;
        }
        return true;
    }

    bool CDataStore::AssertFetchRead(unsigned int pos, unsigned int bytes) {
        if (!InternalFetchRead(pos, bytes, m_buffer, m_base, m_alloc)) {
            return false;
        }
        return true;
    }

    void CDataStore::GetPackedGuid(uint64_t &val) {
        uint64_t guid = 0;
        uint8_t mask = 0; // Read the bitmap; a read past the end leaves it unwritten
        Get(mask);

        for (uint8_t i = 0; i < 8; ++i) {
            if (mask & (1 << i)) {
                uint8_t byte = 0;
                Get(byte);

                guid |= static_cast<uint64_t>(byte) << (i * 8);
            }
        }

        val = guid;
    }


}