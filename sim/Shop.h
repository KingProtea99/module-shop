#pragma once

#include "mealkit/core/Reflect.h"

#include <string>
#include <string_view>
#include <vector>

// Shop (docs/index.md): money in up to 4 currencies, and offers with a price, a stock and a price for selling back.
// The offers are the Book (from the .shop files, not state). The state (Wallet) is integers only, so it hashes, snapshots
// and rolls back like any other field: in a Pawn for one wallet and stock per player, in WorldState for shared ones.
// What a bought thing is (an item, an upgrade, a door) is the game's job: it reads the Result of buy() or the events.
namespace shop {

using mealkit::u32;
using mealkit::u64;
using mealkit::u8;

inline constexpr u32 kMaxOffers = 32;
inline constexpr u32 kMaxCurrencies = 4;
inline constexpr u32 kMaxMoney = 999999999u;
inline constexpr u32 kNone = 0xFFFFFFFFu;

struct Offer {
    u32 price = 0;
    u32 currency = 0;  // index into Book::currency
    u32 sellPrice = 0; // 0: can't be sold back
    u32 stock = 0;     // how many can be bought, 0: any number
};

struct Book {
    Offer offer[kMaxOffers];
    u32 offers = 0;
    u32 currencies = 0;
};

MEALKIT_STRUCT(Wallet) {
    MEALKIT_ARRAY(u32, kMaxCurrencies, money, "Money per currency");
    MEALKIT_ARRAY(u32, kMaxOffers, sold, "Taken from the stock, per offer");
    MEALKIT_ARRAY(u32, kMaxOffers, owned, "Bought and not sold back, per offer");
};

MEALKIT_ENUM(Result, u8, Ok, NoMoney, SoldOut, NotOwned, Unknown)

// How many can still be bought (kNone: any number)
inline u32 left(const Wallet& w, const Book& book, u32 offer) {
    if (offer >= book.offers) return 0;
    const u32 stock = book.offer[offer].stock;
    if (!stock) return kNone;
    return w.sold[offer] < stock ? stock - w.sold[offer] : 0;
}

inline u32 money(const Wallet& w, u32 currency) { return currency < kMaxCurrencies ? w.money[currency] : 0; }

// Adds money, stopping at kMaxMoney. False when nothing changed.
inline bool earn(Wallet& w, u32 currency, u32 amount) {
    if (currency >= kMaxCurrencies || !amount || w.money[currency] >= kMaxMoney) return false;
    const u32 room = kMaxMoney - w.money[currency];
    w.money[currency] += amount < room ? amount : room;
    return true;
}

// Takes the whole amount or nothing
inline bool spend(Wallet& w, u32 currency, u32 amount) {
    if (currency >= kMaxCurrencies || !amount || w.money[currency] < amount) return false;
    w.money[currency] -= amount;
    return true;
}

// Whether buy() would work, for greying out a button
inline Result canBuy(const Wallet& w, const Book& book, u32 offer) {
    if (offer >= book.offers) return Result::Unknown;
    if (!left(w, book, offer)) return Result::SoldOut;
    const Offer& o = book.offer[offer];
    return money(w, o.currency) < o.price ? Result::NoMoney : Result::Ok;
}

inline Result buy(Wallet& w, const Book& book, u32 offer) {
    const Result r = canBuy(w, book, offer);
    if (r != Result::Ok) return r;
    const Offer& o = book.offer[offer];
    w.money[o.currency] -= o.price;
    if (o.stock) ++w.sold[offer];
    if (w.owned[offer] < kMaxMoney) ++w.owned[offer];
    return Result::Ok;
}

// Sells back one bought thing: the money comes back at sellPrice and the stock goes up again
inline Result sell(Wallet& w, const Book& book, u32 offer) {
    if (offer >= book.offers || !book.offer[offer].sellPrice) return Result::Unknown;
    if (!w.owned[offer]) return Result::NotOwned;
    --w.owned[offer];
    if (w.sold[offer]) --w.sold[offer];
    earn(w, book.offer[offer].currency, book.offer[offer].sellPrice);
    return Result::Ok;
}

// Fills the stock again (kNone: every offer)
inline bool restock(Wallet& w, const Book& book, u32 offer) {
    bool changed = false;
    for (u32 i = 0; i < book.offers; ++i) {
        if ((offer != kNone && i != offer) || !w.sold[i]) continue;
        w.sold[i] = 0;
        changed = true;
    }
    return changed;
}

} // namespace shop
