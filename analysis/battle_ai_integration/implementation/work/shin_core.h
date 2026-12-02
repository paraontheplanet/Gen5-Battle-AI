#ifndef SHIN_CORE_H
#define SHIN_CORE_H
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed short s16;
typedef struct { u16 id; u8 power, type; } ShinMove;
typedef struct {
    u16 hp, max_hp, actual_max_hp, speed;
    u8 type[2], status, flagged, roster_id;
    ShinMove moves[4];
} ShinMon;
typedef struct {
    ShinMon party[6], player;
    u8 count, current, toxic, trapped, confused, seeded, disabled, min_stage;
    u8 yawn, yawn_ready, active_type[2];
    ShinMove incoming;
    u8 positive[7], sleep_cure, sleep_talk;
    u8 ground_immune[7], excluded_mask, safe_mask, reactive_trigger;
    u8 choice_trigger, attack_drop, spattack_drop;
    u8 incoming_effect[6][4], outgoing_effect[6][4], potential_effect[6][2];
    u8 selected_effect, effects_valid;
} ShinInput;
typedef struct {
    s16 current_score, best_score;
    u8 scores[6], target, stage, trigger, yawn_penalty, rng_draws;
    u8 rank_bonus;
} ShinResult;
typedef u8 (*ShinRandom)(void *);
typedef u8 (*ShinEffect)(u8, u8, u8);
/* Separate optional policy keeps the historical input ABI and reference core. */
typedef struct { u8 immune_mask, resist_mask, current_effect, damaging; } ShinAttack;
enum { SHIN_NO_BENCH=0, SHIN_SCORE_STAY=1, SHIN_HP_VETO=2,
       SHIN_TRIGGER_FAILED=3, SHIN_SWITCH=4 };
enum { TR_NONE=0, TR_YAWN=1, TR_TOXIC=2, TR_TRAP=3, TR_CONFUSION=4,
       TR_SLEEP=5, TR_SEED=6, TR_DISABLE=7, TR_STAGES=8, TR_INCOMING=9, TR_STATUS=10,
       TR_CHOICE_PP=11, TR_CHOICE_POWER=12, TR_TOXIC_SAFE=13, TR_TWAVE_SAFE=14, TR_BOUNCE=15,
       TR_CHOICE_LOCK=16, TR_ENCORE_ATTACK=17, TR_ENCORE_USELESS=18,
       TR_ENCORE_STATS=19, TR_ENCORE_ROOM=20, TR_ENCORE_RETRY=21,
       TR_ROLE_BLOCKED=22, TR_IMMUNE=23 };
void shin_decide(const ShinInput*, ShinResult*, ShinEffect, ShinRandom, void*);
void shin_decide_attack(const ShinInput*, ShinResult*, ShinEffect, ShinRandom, void*, const ShinAttack*);
void shin_replace(const ShinInput*, ShinResult*, ShinEffect);
u8 shin_rank_bonus(const ShinInput*);
u8 shin_stage_threshold(const ShinInput*);
#endif
