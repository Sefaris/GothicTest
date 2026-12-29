#pragma once
#include <unordered_map>

namespace gothicTest {

// Facts about this object, not all stacks sharing an item instance.
// Ground means an independent world object (including one on a table).
enum class ItemPlace { Unknown, Ground, Held, Equipped, Attached, Container };
enum class Claim { Unmarked, Player, Restricted };

constexpr Claim itemClaim(int owner, int guild, int hero, int heroGuild) {
    if (owner > 0) return owner == hero ? Claim::Player : Claim::Restricted;
    if (guild > 0) return guild == heroGuild ? Claim::Player : Claim::Restricted;
    return Claim::Unmarked;
}

struct ItemLinks {
    bool hand = false;
    bool slot = false;
    bool interaction = false;
    bool model = false;
    bool stored = false;

    constexpr ItemPlace placement() const {
        if (hand) return ItemPlace::Held;
        if (interaction) return ItemPlace::Attached;
        if (slot) return ItemPlace::Equipped;
        if (model) return ItemPlace::Attached;
        if (stored) return ItemPlace::Container;
        return ItemPlace::Unknown;
    }
};

// Request-local identity index. Only selected world objects are keys. An
// inventory stack with the same instance is never a match by itself.
template<class Object>
class ItemIndex {
    struct Entry {
        ItemLinks links;
        Object* host = nullptr;
    };
    std::unordered_map<const Object*, Entry> selected_;
public:
    void track(Object* item) { selected_.try_emplace(item); }
    bool empty() const { return selected_.empty(); }
    void link(Object* host, const Object* item, bool ItemLinks::* evidence) {
        if (!host || !item || host == item) return;
        const auto it = selected_.find(item);
        if (it == selected_.end()) return;
        auto& current = it->second;
        const auto before = current.links.placement();
        current.links.*evidence = true;
        if (current.links.placement() != before) current.host = host;
    }
    ItemPlace placement(const Object* item) const { return selected_.at(item).links.placement(); }
    Object* host(const Object* item) const { return selected_.at(item).host; }
};

struct ItemFacts {
    ItemPlace place = ItemPlace::Unknown;
    Claim claim = Claim::Unmarked;
    bool focusable = false;

    constexpr bool available() const {
        return place == ItemPlace::Ground && focusable && claim != Claim::Restricted;
    }
    constexpr bool attached() const {
        return place == ItemPlace::Held || place == ItemPlace::Equipped || place == ItemPlace::Attached;
    }
};

constexpr const char* placementName(ItemPlace place) {
    switch (place) {
    case ItemPlace::Held: return "held";
    case ItemPlace::Equipped: return "equipped";
    case ItemPlace::Attached: return "attached";
    case ItemPlace::Container: return "container";
    case ItemPlace::Ground: return "ground";
    default: return "unknown";
    }
}

} // namespace gothicTest
