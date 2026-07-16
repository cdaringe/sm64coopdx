#ifndef MB64_BEHAVIOR_DATA_H
#define MB64_BEHAVIOR_DATA_H

#define MB64_FIRE_PIRANHA_BIG_BEH_PARAMS 0x00010000

#include "types.h"

#define MB64_BEHAVIOR_ID_BASE 10000

#define MB64_BEHAVIOR_LIST_AFTER_FIRST(X) \
    X(Badge) \
    X(BlueCoinMotos) \
    X(BreakableBox) \
    X(BreakableBoxFragment) \
    X(BreakableBoxRf) \
    X(BulletBill) \
    X(BulletBillCannon) \
    X(Chicken) \
    X(Cobie) \
    X(Conveyor) \
    X(CosmicProjectile) \
    X(Crablet) \
    X(CrowbarPower) \
    X(ExclamationBox) \
    X(FireBro) \
    X(FireBroBall) \
    X(FirePiranhaPlantBig) \
    X(Flamethrower) \
    X(FlamethrowerFlame) \
    X(FireSpinner) \
    X(FloorSwitchHiddenObjects) \
    X(GreenCoin) \
    X(Hammer) \
    X(HammerBro) \
    X(HiddenObject) \
    X(Moleman) \
    X(Motos) \
    X(MotosHand) \
    X(Noteblock) \
    X(OnOffBlock) \
    X(OnOffButton) \
    X(Phantasm) \
    X(Podoboo) \
    X(Pokey) \
    X(PokeyBodyPart) \
    X(Rex) \
    X(Showrunner) \
    X(ShowrunnerFlame) \
    X(ShowrunnerSpike) \
    X(ShowrunnerTennis) \
    X(ShowrunnerTennisTrail) \
    X(TimedBlock) \
    X(Toad) \
    X(Tuxie) \
    X(Ukiki) \
    X(WoodPlat) \
    X(WoodPlatCol) \
    X(BreakableBoxSmall) \
    X(LoopingPlatform)

#define MB64_BEHAVIOR_LIST(X) \
    X(BMask) \
    MB64_BEHAVIOR_LIST_AFTER_FIRST(X)

enum Mb64BehaviorId {
#define MB64_BEHAVIOR_ENUM(name) id_bhvMb64##name,
    id_bhvMb64BMask = MB64_BEHAVIOR_ID_BASE,
    MB64_BEHAVIOR_LIST_AFTER_FIRST(MB64_BEHAVIOR_ENUM)
#undef MB64_BEHAVIOR_ENUM
    id_bhvMb64Count,
};

#define MB64_BEHAVIOR_DECLARE(name) extern const BehaviorScript bhvMb64##name[];
MB64_BEHAVIOR_LIST(MB64_BEHAVIOR_DECLARE)
#undef MB64_BEHAVIOR_DECLARE

void mb64_behavior_data_register(void);

#endif /* MB64_BEHAVIOR_DATA_H */
