classDiagram
    direction TB

    class ItemManager {
        床のアイテムと宝箱を管理
        +Update(player, roomState)
        +Interact(player)
        +SpawnWeapon(pos, index, rarity, isForSale)
        +SpawnPassive(pos, isForSale)
        +SpawnMoney(pos, amount)
        +SpawnHeal(pos)
        +Drop(pos, weapon)
    }

    class Chest {
        宝箱。中身のアイテムが出る
        +CheckDrop() bool
    }

    class WorldItem {
        <<abstract>>
        床に落ちているアイテムの共通部分
        #position_
        #rarity_
        #isForSale_
        #price_
        +OnPickup(player)*
    }

    class WorldWeapon {
        落ちている武器
    }
    class WorldPassive {
        落ちているパッシブアイテム
    }
    class WorldMoney {
        落ちているお金
    }
    class WorldHeal {
        落ちている回復アイテム
    }

    class Weapon {
    }
    class Passive {
    }

    ItemManager *-- WorldItem : 持つ
    ItemManager *-- Chest : 持つ

    WorldItem <|-- WorldWeapon
    WorldItem <|-- WorldPassive
    WorldItem <|-- WorldMoney
    WorldItem <|-- WorldHeal

    WorldWeapon *-- Weapon : 中に入っている
    WorldPassive *-- Passive : 中に入っている