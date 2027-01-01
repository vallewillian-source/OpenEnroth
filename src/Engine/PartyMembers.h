#pragma once

#include <array>
#include <cassert>

#include "Engine/ModHooks/CampaignRules.h"
#include "Engine/Objects/Character.h"

/**
 * Characters of the party, with capacity for the four MM7 members and the fifth campaign member.
 *
 * The size is fixed when the party is created from the active campaign rules.
 */
class PartyMembers {
 public:
    static constexpr int CAPACITY = 5;

    using value_type = Character;
    using iterator = Character *;
    using const_iterator = const Character *;

    PartyMembers();

    int size() const {
        return _size;
    }

    Character *data() {
        return _characters.data();
    }

    const Character *data() const {
        return _characters.data();
    }

    Character &operator[](int index) {
        assert(index >= 0 && index < _size);
        return _characters[index];
    }

    const Character &operator[](int index) const {
        assert(index >= 0 && index < _size);
        return _characters[index];
    }

    iterator begin() {
        return _characters.begin();
    }

    const_iterator begin() const {
        return _characters.begin();
    }

    iterator end() {
        return _characters.begin() + _size;
    }

    const_iterator end() const {
        return _characters.begin() + _size;
    }

 private:
    std::array<Character, CAPACITY> _characters;
    int _size = 4;
};

inline PartyMembers::PartyMembers() : _size(campaignRules().partySize()) {
    assert(_size >= 4 && _size <= CAPACITY);
}
