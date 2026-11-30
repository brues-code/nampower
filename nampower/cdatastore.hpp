//
// Created by pmacc on 9/27/2024.
//

#pragma once

#include <cstdint>

namespace Nampower {

    // The client's data store, the type of every message it sends and receives. A store made here is one of the
    // client's plain stores: its vtable, so the client's functions grow and free its buffer with Storm memory, and
    // the client's own readers and writers.
    class CDataStore {
    public:
        const void *m_vtable;
        unsigned char *m_buffer;
        unsigned int m_base;        // base offset
        unsigned int m_alloc;       // amount of space allocated, -1 = no ownership of data
        unsigned int m_size;        // total written data (write position)
        unsigned int m_read;        // read position. -1 when not finalized.

        // an empty store for writing, as the client sets one up on its stack
        CDataStore();

        ~CDataStore();

        CDataStore(const CDataStore &) = delete;

        CDataStore &operator=(const CDataStore &) = delete;

        // ends the writing, so the store can be sent
        void Finalize() { m_read = 0; }

        // ends the writing and sends the message to the server (ClientServices::Send)
        void Send();

        // true once a Get has run past the end of the data
        bool Overrun() const { return m_read > m_size; }

        // Each Get reads at the cursor and advances it. When the data ends first, the cursor moves past the end and
        // val keeps its value.
        void Get(uint8_t &val);
        void Get(uint16_t &val);
        void Get(int16_t &val);
        void Get(uint32_t &val);
        void Get(int32_t &val);
        void Get(uint64_t &val);
        void Get(float &val);

        // a GUID written as a mask byte and its nonzero bytes
        void GetPackedGuid(uint64_t &val);

        void Put(uint8_t val);
        void Put(uint16_t val);
        void Put(uint32_t val);
        void Put(uint64_t val);
        void Put(float val);
    };

}
