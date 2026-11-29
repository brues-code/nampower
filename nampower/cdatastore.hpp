//
// Created by pmacc on 9/27/2024.
//

#pragma once

#include <cassert>
#include <cstdlib>
#include <cstdint>
#include <logging.hpp>

namespace Nampower {

    class CDataStore {
    public:
        unsigned char *m_buffer;
        unsigned int m_base;        // base offset
        unsigned int m_alloc;        // amount of space allocated, -1 = no ownership of data
        unsigned int m_size;        // total written data (write position)
        unsigned int m_read;        // read position. -1 when not finalized.

    protected:

        // Buffer Control
        virtual void InternalInitialize(unsigned char *&buffer, unsigned int &, unsigned int &);

        virtual void InternalDestroy(unsigned char *&buffer, unsigned int &, unsigned int &);

        virtual int
        InternalFetchRead(unsigned int, unsigned int size, unsigned char *&data, unsigned int &, unsigned int &);

        virtual int InternalFetchWrite(unsigned int, unsigned int, unsigned char *&, unsigned int &, unsigned int &);

        // Cleanup / Destroy
        void Initialize();

        void Destroy();

    public:

        // Create an empty buffer for writing
        CDataStore() : m_buffer(0), m_base(0), m_alloc(0),
                       m_size(0), m_read((unsigned int) -1) {
            Initialize();
        }

        // Read an already created buffer. Read-Only (no writing)
        CDataStore(void *data, int length) : m_buffer((unsigned char *) data), m_base(0),
                                             m_alloc((unsigned int) -1), m_size(length), m_read(0) {}

        virtual ~CDataStore() { Destroy(); }

        virtual void Reset();

        virtual int IsRead();

        virtual void Finalize();

        void GetPackedGuid(uint64_t &val);

        template<typename T>
        void Put(T val) {
            if ((m_size < m_base) || (m_size + sizeof(T) > m_alloc + m_base)) {
                // make sure we can write sizeof(T) data
                if (!AssertFetchWrite(m_size, sizeof(T))) {
                    return;
                }
            }
            T *pos = (T *) (m_buffer - m_base + m_size);
            *pos = val;

            m_size += sizeof(T);
        }

        template<typename T>
        void Get(T &val) {
            unsigned int bytes = m_read + sizeof(T);
            if (bytes > m_size) {
                m_read = m_size + 1;
                return;
            }

            if ((m_read < m_base) || (bytes > m_alloc + m_base)) {
                if (!AssertFetchRead(m_read, sizeof(T))) {
                    m_read = m_alloc + 1;
                    return;
                }
            }
            val = *(T *) (m_buffer - m_base + m_read);
            m_read += sizeof(T);
        }

        // Assertion Methods
        bool AssertFetchWrite(unsigned int pos, unsigned int bytes);

        bool AssertFetchRead(unsigned int pos, unsigned int bytes);

        // Buffer Related
        virtual void GetBufferParams(const void **, unsigned int *, unsigned int *);

        virtual void DetachBuffer(void **, unsigned *, unsigned int *);
    };

}
