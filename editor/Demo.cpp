// A trader's stall: earn money, buy, sell back and run the stock out.
#include "shop/sim/Shop.h"

#include "mealkit/editor/ModuleDemo.h"

namespace {

using mealkit::u32;
using namespace shop;

struct Goods { const char* title; u32 price, currency, sellPrice, stock; };
constexpr Goods kGoods[] = {{"Potion", 30, 0, 10, 0}, {"Arrows", 15, 0, 5, 0}, {"Iron sword", 120, 0, 60, 1}, {"Lucky charm", 3, 1, 0, 3}};
constexpr const char* kCurrency[] = {"gold", "gem"};

Book demoBook() {
    Book book;
    book.currencies = 2;
    for (const Goods& g : kGoods) book.offer[book.offers++] = {g.price, g.currency, g.sellPrice, g.stock};
    return book;
}

} // namespace

MEALKIT_MODULE_DEMO(shop_demo, "shop", "Earn money, buy from a trader and sell back") {
    static mealkit::editor::ModuleDemo demo;
    static Book book = demoBook();
    static Wallet wallet;

    demo.begin(window, "Money, prices and limited stock. The offers are text files; the wallet is game state.");
    if (demo.restarted()) {
        wallet = {};
        earn(wallet, 0, 100);
        earn(wallet, 1, 4);
    }

    demo.beginMain();
    char words[96];
    std::snprintf(words, sizeof(words), "Trader    %u gold    %u gem", money(wallet, 0), money(wallet, 1));
    demo.section(words);
    if (ImGui::BeginTable("##offers", 4, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_PadOuterX)) {
        ImGui::TableSetupColumn("Offer", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Price", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 6.0f);
        ImGui::TableSetupColumn("##buy", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 5.0f);
        ImGui::TableSetupColumn("##sell", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 5.0f);
        for (u32 i = 0; i < book.offers; ++i) {
            const Goods& g = kGoods[i];
            const u32 rest = left(wallet, book, i);
            ImGui::PushID(static_cast<int>(i));
            ImGui::TableNextRow(ImGuiTableRowFlags_None, ImGui::GetFontSize() * 2.4f);
            ImGui::TableNextColumn();
            if (rest == kNone) ImGui::Text("%s", g.title);
            else ImGui::Text("%s  (%u left)", g.title, rest);
            if (wallet.owned[i]) ImGui::TextDisabled("you have %u", wallet.owned[i]);
            ImGui::TableNextColumn();
            ImGui::Text("%u %s", g.price, kCurrency[g.currency]);
            ImGui::TableNextColumn();
            ImGui::BeginDisabled(canBuy(wallet, book, i) != Result::Ok);
            if (demo.button("Buy", -FLT_MIN) && buy(wallet, book, i) == Result::Ok) demo.event("bought %s for %u %s", g.title, g.price, kCurrency[g.currency]);
            ImGui::EndDisabled();
            ImGui::TableNextColumn();
            ImGui::BeginDisabled(!g.sellPrice || !wallet.owned[i]);
            if (demo.button("Sell", -FLT_MIN) && sell(wallet, book, i) == Result::Ok) demo.event("sold %s for %u %s", g.title, g.sellPrice, kCurrency[g.currency]);
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    demo.endMain();

    demo.beginSide();
    demo.section("Do something");
    if (demo.button("Earn 50 gold", -FLT_MIN) && earn(wallet, 0, 50)) demo.event("earned 50 gold");
    if (demo.button("Find a gem", -FLT_MIN) && earn(wallet, 1, 1)) demo.event("found a gem");
    if (demo.button("Restock", -FLT_MIN) && restock(wallet, book, kNone)) demo.event("stock filled again");
    demo.endSide();

    demo.lookFor({{"Buy the Iron sword", "Only one is in stock: the button goes dim."},
                  {"Sell it back", "The money returns at the selling price and the stock goes up again."},
                  {"Restock", "Every limited offer is full again."}});
    demo.events();
    demo.code("if (shop::buy(slot.wallet, book, press.offer) == shop::Result::Ok) give(slot, press.offer);");
}
