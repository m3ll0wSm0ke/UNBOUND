#include "hospital.h"
#include <cstdio>
#include <string>
namespace unbound {
namespace {
constexpr uint64_t kHealthState = 0x7B4746AD264EF619ull, kIncapacitated = 0x2BFDD4D201674F42ull, kIncapacitate = 0xCE9DC6B2D62696E0ull;
constexpr uint64_t kCanBeIncapacitated = 0x2753BEA2BB08AA07ull, kDownedDuration = 0xBF02DDDA499ADDB5ull;
constexpr uint64_t kReviveDying = 0x645D354421E46E97ull, kResetInjury = 0x82BB5D1CB8C31D00ull;
constexpr uint64_t kPainIsOff = 0xC02AB9DC172DC0E7ull, kScriptedIsOff = 0xD7F9C3F341479E19ull;
constexpr uint32_t kWheel = 0x799A5B50, kSwitch = 0xA081CCED;  // INPUT_CHARACTER_WHEEL, INPUT_SWITCH_CHARACTER
constexpr int kNoHeadGore = 245, kNoLimbGore = 246;  // PCF_DisableHeadGore, PCF_DisableLimbGore
constexpr int kLowHealth = 50;        // Lucia reached the game's own "dying" state at 49 of 180
constexpr unsigned kEnoughHits = 6;   // for when the game's lock lets no health go at all
bool yes(BOOL b) { return (b & 0xFF) != 0; }
bool exists(const Entity& e) { return e.valid() && yes(ENTITY::DOES_ENTITY_EXIST(e)); }
bool isDown(const Entity& p) {
    return vh::invoke<Hash>(kHealthState, p) >= 3 || yes(vh::invoke<BOOL>(kIncapacitated, p));
}
const char* nameOf(uint32_t c) { return c == 0x072B3FF4 ? "Jason" : "Lucia"; }
}  // namespace
void PartnerHospital::say(const char* text, unsigned long long now) {
    const unsigned left = until_ > now ? (unsigned)((until_ - now + 999) / 1000) : 0;
    char b[200];
    snprintf(b, sizeof b, text, nameOf(character_), left / 60, left % 60);
    showNotification(b);
}
void PartnerHospital::frame() {
    if (!until_) return;
    if (PLAYER::PLAYER_PED_ID() == ped_) { leave("the player is the partner now"); return; }
    PAD::DISABLE_CONTROL_ACTION(0, kWheel, FALSE);
    PAD::DISABLE_CONTROL_ACTION(0, kSwitch, FALSE);
}
void PartnerHospital::hide(const Entity& ped) {
    if (hidden_ == ped) return;
    show();
    ENTITY::FREEZE_ENTITY_POSITION(ped, TRUE);  // first: without collision they would fall through the ground
    ENTITY::SET_ENTITY_COLLISION(ped, FALSE, FALSE, FALSE);
    ENTITY::SET_ENTITY_VISIBLE(ped, FALSE);
    hidden_ = ped;
}
void PartnerHospital::show() {
    if (exists(hidden_)) {
        ENTITY::SET_ENTITY_COLLISION(hidden_, TRUE, TRUE, FALSE);
        ENTITY::SET_ENTITY_VISIBLE(hidden_, TRUE);
        ENTITY::FREEZE_ENTITY_POSITION(hidden_, FALSE);
    }
    hidden_ = Entity{};
}
void PartnerHospital::quiet(const Entity& ped) {
    if (!exists(ped) || !yes(AUDIO::IS_ANY_SPEECH_PLAYING(ped))) return;
    AUDIO::STOP_CURRENT_PLAYING_SPEECH(ped, 0);
    if (!cut_) { cut_ = true; log_.info("hospital: a line cut off, still playing %d", yes(AUDIO::IS_ANY_SPEECH_PLAYING(ped))); }
}
void PartnerHospital::mute(const Entity& ped) {
    if (muted_ == ped || !exists(ped)) return;
    unmute();
    hadSpeech_ = yes(AUDIO::IS_AMBIENT_SPEECH_DISABLED(ped));
    hadScripted_ = yes(vh::invoke<BOOL>(kScriptedIsOff, ped));
    hadPain_ = yes(vh::invoke<BOOL>(kPainIsOff, ped));
    cut_ = false;
    quiet(ped);
    AUDIO::STOP_PED_SPEAKING(ped, TRUE);
    AUDIO::SET_IS_SCRIPTED_SPEECH_DISABLED(ped, TRUE);
    AUDIO::DISABLE_PED_PAIN_AUDIO(ped, TRUE);
    muted_ = ped;
    log_.info("hospital: the lead is silent; off before: speech %d scripted %d pain %d", hadSpeech_, hadScripted_, hadPain_);
}
void PartnerHospital::unmute() {
    if (exists(muted_)) {
        if (!hadSpeech_) AUDIO::STOP_PED_SPEAKING(muted_, FALSE);
        if (!hadScripted_) AUDIO::SET_IS_SCRIPTED_SPEECH_DISABLED(muted_, FALSE);
        if (!hadPain_) AUDIO::DISABLE_PED_PAIN_AUDIO(muted_, FALSE);
    }
    muted_ = Entity{};
}
void PartnerHospital::dropBody() {
    if (exists(double_)) {
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(double_, TRUE, TRUE);
        Entity ref = double_;  // the function takes a reference's address and clears it
        PED::DELETE_PED(reinterpret_cast<Any>(&ref));
        log_.info("hospital: double removed, still there %d", exists(double_));
    }
    double_ = Entity{};
    shown_ = false;
}
// Made at the player's first hit, hidden, so that it can take over at once later.
void PartnerHospital::make(const Entity& ped, unsigned long long now) {
    if (double_.valid() || now < makeAt_ || yes(PED::IS_PED_IN_ANY_VEHICLE(ped, FALSE, FALSE, FALSE))) return;
    makeAt_ = now + 30000;  // not again and again when the game refuses
    const uint32_t outfit = outfitSave(ped);
    Ped d;
    const BOOL made = spawnPed(vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, ped), ENTITY::GET_ENTITY_COORDS(ped, FALSE), ENTITY::GET_ENTITY_HEADING(ped), &d);
    BOOL dressed = FALSE;
    if (made && d.valid()) {
        double_ = d;
        ENTITY::FREEZE_ENTITY_POSITION(d, TRUE);
        ENTITY::SET_ENTITY_COLLISION(d, FALSE, FALSE, FALSE);
        ENTITY::SET_ENTITY_VISIBLE(d, FALSE);
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(d, TRUE);
        if (outfit) dressed = outfitApply(d, outfit);
    }
    if (outfit) outfitRelease(outfit);
    log_.info("hospital: double made %d, dressed %d, gore off by the game: head %d limbs %d", made, dressed,
              made && yes(PED::GET_PED_CONFIG_FLAG(d, kNoHeadGore)), made && yes(PED::GET_PED_CONFIG_FLAG(d, kNoLimbGore)));
    if (!dressed) dropBody();  // a double in the wrong clothes is worse than none
}
bool PartnerHospital::dieAsDouble(const Entity& ped) {
    if (!exists(double_) || yes(PED::IS_PED_IN_ANY_VEHICLE(ped, FALSE, FALSE, FALSE))) return false;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(ped, FALSE);
    const float heading = ENTITY::GET_ENTITY_HEADING(ped);
    hide(ped);
    mute(ped);
    heal(ped);  // out of sight, so that they cannot bleed to death for real
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(double_, at, FALSE, FALSE, FALSE, 0.f);
    ENTITY::SET_ENTITY_HEADING(double_, heading);
    ENTITY::SET_ENTITY_COLLISION(double_, TRUE, TRUE, FALSE);
    ENTITY::SET_ENTITY_VISIBLE(double_, TRUE);
    ENTITY::FREEZE_ENTITY_POSITION(double_, FALSE);
    PED::SET_PED_CONFIG_FLAG(double_, kNoHeadGore, FALSE);
    PED::SET_PED_CONFIG_FLAG(double_, kNoLimbGore, FALSE);
    ENTITY::SET_ENTITY_HEALTH(double_, 0, PLAYER::PLAYER_PED_ID(), FALSE, FALSE);
    AUDIO::STOP_PED_SPEAKING(double_, TRUE);  // never undone: it is deleted
    AUDIO::SET_IS_SCRIPTED_SPEECH_DISABLED(double_, TRUE);
    AUDIO::DISABLE_PED_PAIN_AUDIO(double_, TRUE);
    return shown_ = true;
}
void PartnerHospital::heal(const Entity& ped) {
    if (!exists(ped) || yes(ENTITY::IS_ENTITY_DEAD(ped))) return;
    vh::invoke<void>(kDownedDuration, ped, 0.f);
    vh::invoke<void>(kReviveDying, ped);
    PED::REVIVE_INJURED_PED(ped);
    vh::invoke<void>(kResetInjury, ped);
    ENTITY::SET_ENTITY_HEALTH(ped, ENTITY::GET_ENTITY_MAX_HEALTH(ped, FALSE), Entity{}, FALSE, FALSE);
    if (isDown(ped)) TASK::CLEAR_PED_TASKS_IMMEDIATELY(ped, FALSE, FALSE);
    log_.info("hospital: healed, health %d, state %u, incapacitated %d", ENTITY::GET_ENTITY_HEALTH(ped), vh::invoke<Hash>(kHealthState, ped),
              yes(vh::invoke<BOOL>(kIncapacitated, ped)));
}
void PartnerHospital::leave(const char* why) {
    dropBody();
    if (!until_) return;
    until_ = 0;
    const Entity h = hidden_;
    show();
    unmute();
    heal(ped_);
    if (h.valid() && !(h == ped_)) heal(h);
    log_.info("hospital: the stay ends: %s", why);
    ped_ = Entity{};
    hp_ = -1;
}
void PartnerHospital::tick(bool on, const Entity& partner, uint32_t character, unsigned hits, int minutes, unsigned long long now) {
    if (!on) { leave("off"); ped_ = Entity{}; return; }
    if (until_) {
        if (now >= until_) {
            leave("healed");
            return say("UNBOUND: %s is out of hospital. You can swap again.", now);
        }
        const bool here = exists(ped_);
        quiet(muted_);
        if (shown_) quiet(double_);
        if (shown_ && exists(double_) && !yes(ENTITY::IS_ENTITY_ON_SCREEN(double_))) {  // taken away once the player has left
            const Vector3 a = ENTITY::GET_ENTITY_COORDS(double_, FALSE), b = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), FALSE);
            if ((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) > 40.f * 40.f) dropBody();
        }
        if (!checked_ && now >= downAt_ + 1000) {
            checked_ = true;
            if (shown_)
                log_.info("hospital: a second later: double dead %d, gore off: head %d limbs %d; the real one: health %d, dead %d",
                          yes(ENTITY::IS_ENTITY_DEAD(double_)), yes(PED::GET_PED_CONFIG_FLAG(double_, kNoHeadGore)),
                          yes(PED::GET_PED_CONFIG_FLAG(double_, kNoLimbGore)), here ? ENTITY::GET_ENTITY_HEALTH(ped_) : -1, here && yes(ENTITY::IS_ENTITY_DEAD(ped_)));
            else if (here) {
                const bool down = isDown(ped_);
                log_.info("hospital: a second later: health %d, state %u, down %d, dead %d", ENTITY::GET_ENTITY_HEALTH(ped_),
                          vh::invoke<Hash>(kHealthState, ped_), down, yes(ENTITY::IS_ENTITY_DEAD(ped_)));
                if (!down) TASK::TASK_KNOCKED_OUT(ped_, 0, TRUE);  // the game did not put them down: this does
            }
        }
        // Taken away when nobody looks, or after 25 seconds in any case.
        if (!gone_ && now >= downAt_ + 8000 && (!here || !yes(ENTITY::IS_ENTITY_ON_SCREEN(ped_)) || now >= downAt_ + 25000)) {
            gone_ = true;
            log_.info("hospital: taken away");
            say("UNBOUND: %s was taken to hospital. Swapping is back in %u:%02u.", now);
        }
        // The game may bring them back in another body meanwhile.
        if (gone_ && exists(partner) && !(partner == PLAYER::PLAYER_PED_ID())) { hide(partner); mute(partner); }
        return;
    }
    if (!exists(partner) || partner == PLAYER::PLAYER_PED_ID()) { dropBody(); ped_ = Entity{}; return; }
    if (hits != seen_ && partner == ped_) {
        hitAt_ = now;
        make(partner, now);
    }
    seen_ = hits;
    if (double_.valid() && now >= hitAt_ + 60000) {  // the player let them be
        dropBody();
        makeAt_ = 0;
        hits_ = hits;
    }
    if (!exists(partner)) return;  // making a double takes a few frames
    const int hp = ENTITY::GET_ENTITY_HEALTH(partner);
    if (!(partner == ped_)) { dropBody(); ped_ = partner; character_ = character; hits_ = hits; hp_ = hp; return; }
    if (hits == hits_) { hp_ = hp; return; }  // not attacked since they were last well
    const bool dead = yes(ENTITY::IS_ENTITY_DEAD(partner)), down = isDown(partner);
    if (!dead && !down && hp > kLowHealth && !(hits - hits_ >= kEnoughHits && hp >= hp_)) return;
    log_.info("hospital: %s is down: health %d -> %d, %u hits, down by the game %d, dead %d", nameOf(character), hp_, hp, hits - hits_, down, dead);
    hits_ = hits;
    downAt_ = now;
    until_ = now + (unsigned long long)(minutes < 1 ? 1 : minutes) * 60000;
    makeAt_ = 0;
    checked_ = gone_ = false;
    if (dieAsDouble(partner)) {
        gone_ = true;
        log_.info("hospital: the double dies in their place");
        return say("UNBOUND: %s is down. No swapping for %u:%02u.", now);
    }
    mute(partner);
    if (!down && !dead) {
        vh::invoke<void>(kCanBeIncapacitated, partner, TRUE);
        vh::invoke<BOOL>(kIncapacitate, partner);
    }
    if (!dead) vh::invoke<void>(kDownedDuration, partner, -1.f);
    say("UNBOUND: %s is badly hurt. No swapping for %u:%02u.", now);
}
}
