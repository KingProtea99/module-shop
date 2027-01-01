# Shop

Money, prices and limited stock, for a village trader, a shop between rounds or an upgrade counter. You write the offers as text; the module keeps the money and the stock, and tells your game what was bought.

- Version 0.1.2, engine 0.9.74 or later, requires the `sim` engine module
- State: `shop::Wallet`
- Code: `sim/Shop.h` (rules), `sim/ShopSystem.cpp` (registered system), `view/ShopView.h` (screen), `editor/Demo.cpp` (demo in the editor)

## Adding

```
tools\module.ps1 add -Project <your project> shop
```

Copy `modules/shop/docs/examples/camp.shop` to your project's `assets/shop/` and edit it.

## Writing offers

```
@format shop 1

offer potion
  title Potion
  price 30
  sellPrice 10

offer charm
  price 3
  currency gem
  stock 3
```

| Line | Meaning |
|---|---|
| `price` | Needed. Whole number |
| `title` | What the screen shows: a strings key or the text (default: the offer's name) |
| `currency` | A name (default `gold`). Up to 4 in all files together |
| `sellPrice` | What selling one back pays. Not more than the price; 0 or left out: can't be sold |
| `stock` | How many can be bought. Left out: any number |

At most 32 offers. A mistake is reported with its file and line, and the shop then has no offers at all.

## Designer surface

With module composition, no code is needed:

```
kind Match
  use shop
    startMoney 50
order
  shop
```

Under `kind Pawn` instead, each player has their own money and stock.

| | Names |
|---|---|
| Events | `earned`, `spent`, `bought`, `sold`, `refused`. `from` picks an offer or a currency. A row's amount is multiplied by the money for `earned` and `spent`, by 1 for the others |
| Actions | `earn`, `spend` (with a currency, amount), `buy`, `sell`, `restock` (with an offer; `restock` with a currency restocks all its offers) |

A flow row that pays for a finished quest:

```
row reward
when quest.completed
from gather_wood
run shop.earn
with gold
amount 50
```

**Respawns.** On `kind Pawn`, a player's money and stock belong to that one character object. If your game makes a new Pawn at every respawn (projects from the templates do after a fall), the new one starts over. Either let the same Pawn come back, as `health` does with `respawn`, or have the game declare a `Player` kind and put the system there. That takes a little code: `systems.setup(composition, {"Pawn", "Player"}, ...)`, `systems.place(state.parts, "Player", slot, tick)` for every player at match start and when one joins, and `mealkit::sim::Id<PlayerSlot>{slot, 1}` as the id for `systems.act`. A flow row stays with the object that reported the event, so it does not reach from a `Pawn` system to a `Player` system.

## From code

```cpp
#include "shop/sim/ShopSystem.h"
// in your WorldState
MEALKIT_FIELD(shop::Wallet, wallet, {}, "Wallet");

if (shop::buy(state.wallet, files.book, offer) == shop::Result::Ok) giveItem(offer);
```

`shop::read` turns the text of `.shop` files into `files`. `earn`, `spend`, `buy`, `sell`, `restock`, `canBuy` and `left` take only the wallet and the book.

## The screen

`assets/ui/shop_window.ui` shows the money and one row per offer. Fill its view model every frame with `shop::fill(vm, wallet, files, ctx.strings)`, set `vm.open`, and handle the `shop.buy` action: the action's list index is the offer.

A button press reaches only this PC: send it to the simulation as a command (`mealkit::sim::sendCommand`, the row number in it) and act on it in `World::step()`, so every player sees the same result.

## Version history

- 0.1.3: the game text in Japanese, Chinese (Simplified and Traditional), Spanish, French, German and Brazilian Portuguese (machine translated)
- 0.1.2: the docs say what a respawn resets on `kind Pawn`, and how to keep it
- 0.1.0: first version
