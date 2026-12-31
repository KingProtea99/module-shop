// Registers shop for module composition (docs/index.md "Designer surface")
#include "shop/sim/ShopSystem.h"

#include "mealkit/core/Hash.h"
#include "mealkit/core/SystemRegistry.h"
#include "mealkit/core/TextFormat.h"

namespace shop {

using mealkit::f32;
using mealkit::systems::Components;
using mealkit::systems::Context;
using mealkit::systems::FileNames;
using mealkit::systems::kNoObject;
using mealkit::systems::SourceFile;

namespace {

inline constexpr mealkit::text::Format kFormat{"shop", 1};

enum Event : u32 { kEarned, kSpent, kBought, kSold, kRefused };
enum Action : u32 { kEarn, kSpend, kBuy, kSell, kRestock };

bool number(const std::string& text, u32& out) {
    u64 value = 0;
    if (text.empty()) return false;
    for (const char c : text) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + static_cast<u64>(c - '0');
        if (value > kMaxMoney) return false;
    }
    out = static_cast<u32>(value);
    return true;
}

} // namespace

bool read(Files& out, const std::vector<SourceFile>& files, FileNames& names, std::vector<std::string>& errors) {
    const size_t before = errors.size();
    out = {};
    for (const SourceFile& f : files) {
        std::vector<mealkit::text::Block> blocks;
        mealkit::text::readBlocks(f.text, kFormat, f.asset, "offer", blocks, errors);
        for (const mealkit::text::Block& b : blocks) {
            const std::string where = f.asset + "(" + std::to_string(b.line) + "): ";
            if (out.offer(b.name) != kNone) {
                errors.push_back(where + "another file has an offer '" + b.name + "' too");
                continue;
            }
            if (out.book.offers >= kMaxOffers) {
                errors.push_back(where + "more than " + std::to_string(kMaxOffers) + " offers");
                continue;
            }
            Offer offer;
            std::string title = b.name, currency = "gold";
            bool priced = false;
            for (const auto& [key, value] : b.fields) {
                if (key == "title") title = value;
                else if (key == "currency") currency = value;
                else if (key == "price" && number(value, offer.price)) priced = true;
                else if ((key == "sellPrice" && number(value, offer.sellPrice)) || (key == "stock" && number(value, offer.stock))) continue;
                else errors.push_back(where + "can't read '" + key + " " + value + "'");
            }
            if (!priced) errors.push_back(where + "'" + b.name + "' needs a price");
            if (offer.sellPrice > offer.price) errors.push_back(where + "'" + b.name + "' sells back for more than it costs");
            offer.currency = out.currency(currency);
            if (offer.currency == kNone) {
                if (out.currencies.size() >= kMaxCurrencies) {
                    errors.push_back(where + "more than " + std::to_string(kMaxCurrencies) + " currencies");
                    continue;
                }
                offer.currency = static_cast<u32>(out.currencies.size());
                out.currencies.push_back(currency);
            }
            out.book.offer[out.book.offers++] = offer;
            out.offers.push_back(b.name);
            out.titles.push_back(title);
        }
    }
    out.book.currencies = static_cast<u32>(out.currencies.size());
    for (const std::string& c : out.currencies)
        if (out.offer(c) != kNone) errors.push_back("shop: '" + c + "' is both an offer and a currency");
    if (errors.size() != before) out = {}; // a broken set sells nothing rather than half of it
    mealkit::Hasher h;
    for (const std::string& n : out.offers) h.bytes(n.data(), n.size() + 1);
    h.bytes("|", 1);
    for (const std::string& n : out.currencies) h.bytes(n.data(), n.size() + 1);
    out.numbering = static_cast<u32>(h.value ^ (h.value >> 32));
    names.with = out.offers;
    names.with.insert(names.with.end(), out.currencies.begin(), out.currencies.end());
    names.events = names.with;
    return errors.size() == before;
}

namespace {

// A new wallet: also when offers were added, removed or renamed while the match runs (solo play), which renumbers them
void attach(Context& c, Shop& s, u32) {
    const Files& files = c.dataAs<Files>();
    s = {};
    s.files = files.numbering;
    if (files.book.currencies) earn(s.wallet, 0, c.tuningAs<Tuning>().startMoney);
}

void follow(Context& c, Shop& s, u32 slot) {
    if (s.files != c.dataAs<Files>().numbering) attach(c, s, slot);
}

void stepAll(Context& c, Components<Shop> all) {
    all.forEach([&](Shop& s, u32 slot) { follow(c, s, slot); });
}

// Context::name: an offer (buy, sell, restock) or a currency (earn, spend). restock with the name of a currency: every offer in it.
bool act(Context& c, Shop& s, u32 slot, u32 action, f32 amount) {
    const Files& files = c.dataAs<Files>();
    follow(c, s, slot);
    if (!c.name) return false;
    const u32 offer = files.offer(c.name);
    const u32 currency = files.currency(c.name);
    const auto tell = [&](u32 event, const std::string& name, u32 value) {
        c.emit(event, slot, kNoObject, static_cast<f32>(value), name.c_str());
    };
    switch (action) {
    case kEarn:
    case kSpend: {
        if (currency == kNone || !(amount >= 1.0f && amount < 1e9f)) return false; // const-ok: above any count, below u32
        const u32 n = static_cast<u32>(amount);
        const bool done = action == kEarn ? earn(s.wallet, currency, n) : spend(s.wallet, currency, n);
        if (done) tell(action == kEarn ? kEarned : kSpent, files.currencies[currency], n);
        else if (action == kSpend) tell(kRefused, files.currencies[currency], n);
        return done;
    }
    case kBuy:
    case kSell: {
        if (offer == kNone) return false;
        const Result r = action == kBuy ? buy(s.wallet, files.book, offer) : sell(s.wallet, files.book, offer);
        const Offer& o = files.book.offer[offer];
        if (r != Result::Ok) tell(kRefused, files.offers[offer], 1);
        else tell(action == kBuy ? kBought : kSold, files.offers[offer], action == kBuy ? o.price : o.sellPrice);
        return r == Result::Ok;
    }
    case kRestock:
        if (offer != kNone) return restock(s.wallet, files.book, offer);
        if (currency != kNone) {
            bool changed = false;
            for (u32 i = 0; i < files.book.offers; ++i)
                if (files.book.offer[i].currency == currency) changed = restock(s.wallet, files.book, i) || changed;
            return changed;
        }
        return false;
    default: return false;
    }
}

} // namespace

MEALKIT_SYSTEM(shop, "shop") {
    system.component<Shop>();
    system.tuningType<Tuning>();
    system.files<Files, &read>("shop", ".shop");
    system.events = {"earned", "spent", "bought", "sold", "refused"};
    system.actions = {"earn", "spend", "buy", "sell", "restock"};
    system.named = {"earn", "spend", "buy", "sell", "restock"};
    system.onInit<Shop, &attach>();
    system.onStep<Shop, &stepAll>();
    system.onAct<Shop, &act>();
}

} // namespace shop
