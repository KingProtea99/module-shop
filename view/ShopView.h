#pragma once

#include "shop/sim/ShopSystem.h"

#include <string>
#include <string_view>

// Shop screen values for a view model (assets/ui/shop_window.ui). Fill it every frame with fill(); when a row's button is
// pressed, ask the simulation to buy offer `index`.
namespace shop {

MEALKIT_STRUCT(RowVm) {
    MEALKIT_FIELD(std::string, title, {}, "What is sold");
    MEALKIT_FIELD(std::string, price, {}, "Price, \"30 gold\"");
    MEALKIT_FIELD(std::string, stock, {}, "Left, \"x3\" (empty: any number)");
    MEALKIT_FIELD(u32, index, 0, "Offer number");
    MEALKIT_FIELD(bool, blocked, false, "Can't be done now (shown dimmed)");
    MEALKIT_FIELD(bool, can, false, "Can be bought now");
    MEALKIT_FIELD(bool, soldOut, false, "None left");
};

MEALKIT_VIEWMODEL(ShopVm) {
    MEALKIT_FIELD(bool, open, false, "The shop is shown");
    MEALKIT_FIELD(std::string, money, {}, "Money, \"120 gold   3 gem\"");
    MEALKIT_LIST(RowVm, rows, kMaxOffers, "Offers");
};

// The strings file line of a key when there is one, otherwise the text itself. `strings` has has(key) and get(key).
template <class Strings>
inline std::string textOf(const Strings& strings, const std::string& key) {
    if (strings.has(key)) return std::string(strings.get(key));
    return key;
}

template <class Strings>
inline void fill(ShopVm& vm, const Wallet& wallet, const Files& files, const Strings& strings) {
    vm.money.clear();
    for (u32 c = 0; c < files.book.currencies; ++c) {
        if (c) vm.money += "   ";
        vm.money += std::to_string(money(wallet, c)) + " " + textOf(strings, files.currencies[c]);
    }
    vm.rowsCount = 0;
    for (u32 i = 0; i < files.book.offers; ++i) {
        const Offer& offer = files.book.offer[i];
        const u32 rest = left(wallet, files.book, i);
        RowVm& row = vm.rows[vm.rowsCount++];
        row.title = textOf(strings, files.titles[i]);
        row.price = std::to_string(offer.price) + " " + textOf(strings, files.currencies[offer.currency]);
        row.stock = rest == kNone ? std::string() : "x" + std::to_string(rest);
        row.index = i;
        row.soldOut = rest == 0;
        row.can = canBuy(wallet, files.book, i) == Result::Ok;
        row.blocked = !row.can;
    }
}

} // namespace shop
