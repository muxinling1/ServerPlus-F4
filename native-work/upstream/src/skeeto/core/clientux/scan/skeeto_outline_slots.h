#pragma once
#include <cstdint>

// Sparse index + dense active records. Successive map lifetimes can reuse an
// entity index; the full handle remains the identity for lookup and restoration.
template<class Slot, unsigned MaxIndex = 2047>
class OutlineSlots {
    struct Entry { int handle; Slot slot; };
    Entry entries_[MaxIndex]{};
    std::uint16_t position_[MaxIndex + 1]{};
    int size_ = 0;

    static unsigned Index(int handle) { return unsigned(handle) & 0xfffu; }
    void EraseAt(int i) {
        position_[Index(entries_[i].handle)] = 0;
        if (i != --size_) {
            entries_[i] = entries_[size_];
            position_[Index(entries_[i].handle)] = std::uint16_t(i + 1);
        }
    }

public:
    int Size() const { return size_; }

    int Find(int handle) const {
        const unsigned index = Index(handle);
        if (!index || index > MaxIndex || !position_[index]) return -1;
        const int i = position_[index] - 1;
        return entries_[i].handle == handle ? i : -1;
    }

    template<class Acquire>
    bool Add(int handle, Acquire acquire) {
        const unsigned index = Index(handle);
        if (!index || index > MaxIndex || position_[index]) return false;
        auto& entry = entries_[size_];
        entry = {handle, {}};
        if (!acquire(entry.slot)) return false;
        position_[index] = std::uint16_t(++size_);
        return true;
    }

    template<class Release>
    void RemoveAt(int i, Release release) {
        if (i < 0) return;
        release(entries_[i].slot);
        EraseAt(i);
    }

    template<class Drop>
    void RemoveIf(Drop drop) {
        for (int i = 0; i < size_; ) {
            if (drop(entries_[i].slot)) EraseAt(i);
            else ++i;
        }
    }
};
