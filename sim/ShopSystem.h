#pragma once

#include "shop/sim/Shop.h"

#include "mealkit/core/Composition.h"

// The registered system (sim/ShopSystem.cpp, docs/index.md "Designer surface"): its offers are the project's assets/shop/*.shop files
namespace shop {

// What the files hold. View code reads it with runner.fileData<shop::Files>("shop")
struct Files {
    Book book;
    u32 numbering = 0;                   // changes when offers or currencies are numbered differently
    std::vector<std::string> offers;     // offer names
    std::vector<std::string> titles;     // per offer: what the screen shows (a strings key or the text)
    std::vector<std::string> currencies; // currency names, in the order first seen

    u32 offer(std::string_view name) const {
        for (u32 i = 0; i < offers.size(); ++i)
            if (offers[i] == name) return i;
        return kNone;
    }
    u32 currency(std::string_view name) const {
        for (u32 i = 0; i < currencies.size(); ++i)
            if (currencies[i] == name) return i;
        return kNone;
    }
};

// Reads .shop texts. Also usable without composition: a game can load its own file and call this.
bool read(Files& out, const std::vector<mealkit::systems::SourceFile>& files, mealkit::systems::FileNames& names, std::vector<std::string>& errors);

MEALKIT_STRUCT(Tuning) {
    MEALKIT_FIELD(u32, startMoney, 0, "Money at the start, in the first currency|range=0..1000000");
};

// State of the registered system
MEALKIT_STRUCT(Shop) {
    MEALKIT_FIELD(Wallet, wallet, {}, "Wallet");
    MEALKIT_FIELD(u32, files, 0, "Which shop files the numbers belong to");
};

inline const Shop* shopOf(const mealkit::systems::ComponentStore& parts, const char* kind = mealkit::systems::kMatchKind, u32 slot = 0) {
    return parts.find<Shop>(kind, slot, "shop");
}

} // namespace shop
