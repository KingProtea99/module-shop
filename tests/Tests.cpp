// Shop module tests: loading and its problems, buying, selling, stock, hashing, the registered system, the screen's values, the example.
#include "shop/sim/ShopSystem.h"
#include "shop/view/ShopView.h"

#include "mealkit/core/Composition.h"
#include "mealkit/core/Hash.h"
#include "mealkit/platform/Paths.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <type_traits>

static int g_failed = 0;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            std::printf("%s(%d): FAIL %s\n", __FILE__, __LINE__, #x);                                                  \
            ++g_failed;                                                                                                \
        }                                                                                                              \
    } while (0)

using namespace shop;
using mealkit::f32;
namespace sys = mealkit::systems;

static_assert(std::is_trivially_copyable_v<Wallet> && !mealkit::reflect::hasStringField<Wallet>());

struct NoStrings {
    bool has(const std::string&) const { return false; }
    std::string get(const std::string&) const { return {}; }
};

static bool mentions(const std::vector<std::string>& errors, const char* text) {
    for (const std::string& e : errors)
        if (e.find(text) != std::string::npos) return true;
    return false;
}

static void rules() {
    Book book;
    book.offers = 2;
    book.currencies = 2;
    book.offer[0] = {30, 0, 10, 0};
    book.offer[1] = {5, 1, 0, 1};
    Wallet w;
    CHECK(buy(w, book, 0) == Result::NoMoney && earn(w, 0, 70) && buy(w, book, 0) == Result::Ok && w.money[0] == 40 && w.owned[0] == 1);
    CHECK(buy(w, book, 0) == Result::Ok && buy(w, book, 0) == Result::NoMoney && w.money[0] == 10);
    CHECK(sell(w, book, 0) == Result::Ok && w.money[0] == 20 && w.owned[0] == 1);
    CHECK(sell(w, book, 1) == Result::Unknown && buy(w, book, 7) == Result::Unknown && left(w, book, 7) == 0);
    CHECK(earn(w, 1, 100) && left(w, book, 1) == 1 && buy(w, book, 1) == Result::Ok && buy(w, book, 1) == Result::SoldOut && left(w, book, 1) == 0);
    CHECK(restock(w, book, kNone) && left(w, book, 1) == 1 && !restock(w, book, kNone));
    CHECK(!spend(w, 0, 21) && spend(w, 0, 20) && !spend(w, 0, 0) && !earn(w, 9, 1));
    CHECK(earn(w, 0, 0xFFFFFFFFu) && w.money[0] == kMaxMoney && !earn(w, 0, 1));
    Wallet a, b;
    CHECK(mealkit::reflect::hashOf(a) == mealkit::reflect::hashOf(b));
    earn(b, 0, 1);
    CHECK(mealkit::reflect::hashOf(a) != mealkit::reflect::hashOf(b));
}

static void loading() {
    Files files;
    sys::FileNames names;
    std::vector<std::string> errors;
    CHECK(read(files, {{"shop/a.shop", "@format shop 1\noffer a\n  price 1\noffer b\n  price 2\n  currency gem\n  stock 2\n"}}, names, errors));
    CHECK(files.book.offers == 2 && files.book.currencies == 2 && files.offer("b") == 1 && files.currency("gem") == 1 && names.with.size() == 4);
    const char* bad = "@format shop 1\noffer a\n  price x\noffer b\n  price 1\n  sellPrice 2\noffer c\n  price 1\n  colour red\noffer gold\n  price 1\n";
    CHECK(!read(files, {{"shop/bad.shop", bad}}, names, errors) && files.book.offers == 0);
    CHECK(mentions(errors, "can't read 'price x'") && mentions(errors, "'a' needs a price") && mentions(errors, "sells back for more"));
    CHECK(mentions(errors, "can't read 'colour red'") && mentions(errors, "both an offer and a currency"));
    errors.clear();
    std::string many = "@format shop 1\n";
    for (int i = 0; i < 5; ++i) many += "offer o" + std::to_string(i) + "\n  price 1\n  currency c" + std::to_string(i) + "\n";
    CHECK(!read(files, {{"shop/many.shop", many}}, names, errors) && mentions(errors, "more than 4 currencies"));
}

static void composed() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "mealkit_shop_tests";
    fs::remove_all(dir);
    fs::create_directories(dir / "assets/shop");
    std::ofstream(dir / "assets/shop/camp.shop", std::ios::binary) << "@format shop 1\noffer potion\n  price 30\n  sellPrice 10\n  stock 2\n";
    const std::string before = mealkit::projectRoot();
    mealkit::setProjectRoot(dir.string());

    sys::Composition composition;
    std::vector<std::string> errors;
    CHECK(sys::parseComposition("@format compose 1\nkind Match\n  use shop\n    startMoney 50\norder\n  shop\n", "game.compose", composition, errors));
    sys::Runner runner;
    sys::ComponentStore parts;
    CHECK(runner.setup(composition, {}, parts, errors));
    for (const std::string& e : errors) std::printf("%s\n", e.c_str());
    const Shop* s = shopOf(parts);
    CHECK(s && s->wallet.money[0] == 50);
    const auto act = [&](const char* action, f32 amount, const char* with) { return runner.actMatch(parts, "shop", action, amount, 1, with); };
    runner.clearEvents();
    CHECK(act("buy", 1, "potion") && !act("buy", 1, "potion") && !act("buy", 1, "gold") && !act("buy", 1, nullptr));
    CHECK(s->wallet.money[0] == 20 && s->wallet.owned[0] == 1);
    CHECK(runner.events().size() == 2 && std::strcmp(runner.events()[1].event.name, "potion") == 0);
    CHECK(act("earn", 40, "gold") && !act("earn", 0, "gold") && !act("spend", 1000, "gold") && act("spend", 30, "gold") && s->wallet.money[0] == 30);
    CHECK(act("buy", 1, "potion") && !act("buy", 1, "potion") && act("restock", 1, "gold") && act("sell", 1, "potion") && s->wallet.money[0] == 10);

    mealkit::setProjectRoot(before);
    fs::remove_all(dir);
}

static void screen(const std::string& moduleFolder) {
    std::ifstream in(moduleFolder + "/docs/examples/camp.shop", std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    Files files;
    sys::FileNames names;
    std::vector<std::string> errors;
    CHECK(read(files, {{"shop/camp.shop", text.str()}}, names, errors) && errors.empty() && files.book.offers == 3);
    Wallet w;
    earn(w, 0, 100);
    ShopVm vm;
    fill(vm, w, files, NoStrings{});
    CHECK(vm.money == "100 gold   0 gem" && vm.rowsCount == 3 && vm.rows[0].title == "Potion" && vm.rows[0].price == "30 gold");
    CHECK(vm.rows[0].can && !vm.rows[1].can && vm.rows[1].stock == "x1" && vm.rows[0].stock.empty() && !vm.rows[2].soldOut);
}

int main() {
    rules();
    loading();
    composed();
    screen(SHOP_MODULE_DIR);
    if (g_failed) {
        std::printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("shop tests passed\n");
    return 0;
}
