#pragma once

#include "types.h"

#include <algorithm>
#include <cstddef>
#include <deque>

namespace Nampower {
    // A bounded list of casts. The cast history pushes each cast at the front, so its front is the newest; the
    // non GCD queue pushes at the back and pops the front, first in first out. A push past maxSize drops the entry
    // at the other end. A pointer an entry gives stays valid until that entry is popped or dropped.
    class CastQueue {
        size_t maxSize;
        std::deque<CastSpellParams> entries;

        template<typename Match>
        CastSpellParams *findFromFront(Match match) {
            auto const it = std::find_if(entries.begin(), entries.end(), match);
            return it != entries.end() ? &*it : nullptr;
        }

        template<typename Match>
        CastSpellParams *findFromBack(Match match) {
            auto const it = std::find_if(entries.rbegin(), entries.rend(), match);
            return it != entries.rend() ? &*it : nullptr;
        }

        static auto spellWithResult(uint32_t spellId, CastResult result) {
            return [=](const CastSpellParams &p) { return p.spellId == spellId && p.castResult == result; };
        }

    public:
        explicit CastQueue(size_t maxSize) : maxSize(maxSize) {}

        bool isEmpty() const {
            return entries.empty();
        }

        void pushFront(const CastSpellParams &params) {
            entries.push_front(params);
            if (entries.size() > maxSize) {
                entries.pop_back();
            }
        }

        void push(const CastSpellParams &params) {
            entries.push_back(params);
            if (entries.size() > maxSize) {
                entries.pop_front();
            }
        }

        CastSpellParams pop() {
            if (entries.empty()) {
                return CastSpellParams{};
            }
            auto const result = entries.front();
            entries.pop_front();
            return result;
        }

        CastSpellParams *peek() {
            return entries.empty() ? nullptr : &entries.front();
        }

        CastSpellParams *findSpellId(uint32_t spellId) {
            return findFromFront([=](const CastSpellParams &p) { return p.spellId == spellId; });
        }

        CastSpellParams *findGcdCategory(uint32_t gcdCategory) {
            return findFromFront([=](const CastSpellParams &p) { return p.gcdCategory == gcdCategory; });
        }

        CastSpellParams *findOldestWaitingForServerSpellId(uint32_t spellId) {
            return findFromBack(spellWithResult(spellId, CastResult::WAITING_FOR_SERVER));
        }

        CastSpellParams *findNewestWaitingForServerSpellId(uint32_t spellId) {
            return findFromFront(spellWithResult(spellId, CastResult::WAITING_FOR_SERVER));
        }

        CastSpellParams *findNewestSuccessfulSpellId(uint32_t spellId) {
            return findFromFront(spellWithResult(spellId, CastResult::SERVER_SUCCESS));
        }
    };
}
