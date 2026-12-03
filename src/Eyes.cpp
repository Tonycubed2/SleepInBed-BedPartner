#include "PCH.h"

#include "Eyes.h"

// Sleep In Bed 1.4 opens the eyes once, in its SitSleepStateChanged hook, at the moment the sleeper's
// state leaves "sleeping" (start of getting up): it resets the face once and never looks again. The
// get-up animation still runs for a few seconds after that, and if the eyes get closed again meanwhile
// they stay closed until a reload (reported on Nexus). This watches each sleeper while getting up and
// for a few seconds after standing: eyes still fully closed for longer than a blink -> opened again
// with the same face reset Sleep In Bed uses, and logged.

namespace Eyes
{
	namespace
	{
		constexpr float kWatchAfterStanding = 8.0f;  // seconds after reaching normal state
		constexpr float kClosedTooLong = 1.5f;       // a blink is ~0.2 s
		constexpr float kClosed = 0.9f;              // blink modifier value counted as closed

		using Clock = std::chrono::steady_clock;

		struct Sleeper
		{
			bool              inBed{ false };
			bool              watching{ false };
			Clock::time_point standing{};
			bool              closed{ false };
			Clock::time_point closedSince{};
			int               reopened{ 0 };
			Clock::time_point lastSleepLog{};
			int               sleepLogs{ 0 };
			bool              forced{ false };  // we hold the eyes closed through the modifier keyframe (followers)
		};

		std::unordered_map<RE::FormID, Sleeper> g_sleepers;  // main thread only
		std::mutex                              g_trackLock;
		std::vector<RE::FormID>                 g_toTrack;
		std::atomic<bool>                       g_tickQueued{ false };

		const char* NameOf(RE::Actor* a_actor)
		{
			const char* name = a_actor ? a_actor->GetDisplayFullName() : nullptr;
			return name && *name ? name : "?";
		}

		float Seconds(Clock::time_point a_since)
		{
			return std::chrono::duration<float>(Clock::now() - a_since).count();
		}

		float BlinkValue(RE::BSFaceGenAnimationData* a_face)
		{
			return a_face->modifier3.count > 0 ? a_face->modifier3.values[0] : -1.0f;
		}

		void Reopen(RE::Actor* a_actor, RE::BSFaceGenAnimationData* a_face, Sleeper& a_sleeper)
		{
			++a_sleeper.reopened;
			SKSE::log::info("[eyes] {:08X} ({}) eyes still closed {:.1f} s after getting up (blink={:.2f} hold={} stage={}): opened again", a_actor->GetFormID(), NameOf(a_actor), Seconds(a_sleeper.closedSince), BlinkValue(a_face), a_face->unk21A, static_cast<std::uint32_t>(a_face->eyesBlinkingStage));
			a_face->unk21A = 0;
			a_face->Reset(0.0f, false, true, false, false);
			a_face->eyesBlinkingStage = RE::BSFaceGenAnimationData::EyesBlinkingStage::BlinkDelay;
			a_face->eyesBlinkingTimer = 0.0f;
			a_sleeper.closed = false;
		}

		// Followers asleep: Sleep In Bed's blink hold reaches the face data (blink 1.00) but not the face on screen
		// (Willow and Herika sleep with open eyes, the player's eyes close). The modifier keyframe is the one the
		// console "mfg modifier" command writes, which closes NPC eyes on screen: hold blink left/right at 1 there
		// while asleep, and set them back to 0 when getting up.
		void HoldEyesClosed(RE::Actor* a_actor, Sleeper& a_sleeper, bool a_closed)
		{
			auto* face = a_actor->GetFaceGenAnimationData();
			if (!face || face->modifierKeyFrame.count < 2) {
				return;
			}
			const float v = a_closed ? 1.0f : 0.0f;
			if (face->modifierKeyFrame.values[0] != v || face->modifierKeyFrame.values[1] != v) {
				face->modifierKeyFrame.SetValue(0, v);
				face->modifierKeyFrame.SetValue(1, v);
			}
			if (a_closed && !a_sleeper.forced) {
				SKSE::log::info("[eyes] {:08X} ({}) asleep: eyes held closed through the modifier keyframe", a_actor->GetFormID(), NameOf(a_actor));
			} else if (!a_closed && a_sleeper.forced) {
				SKSE::log::info("[eyes] {:08X} ({}) getting up: eyes released", a_actor->GetFormID(), NameOf(a_actor));
			}
			a_sleeper.forced = a_closed;
		}

		void Check(RE::Actor* a_actor, Sleeper& a_sleeper)
		{
			const auto state = a_actor->AsActorState()->GetSitSleepState();
			if (state == RE::SIT_SLEEP_STATE::kIsSleeping && a_actor != RE::PlayerCharacter::GetSingleton()) {
				HoldEyesClosed(a_actor, a_sleeper, true);
			} else if (a_sleeper.forced) {
				HoldEyesClosed(a_actor, a_sleeper, false);
			}
			if (state == RE::SIT_SLEEP_STATE::kIsSleeping) {
				if (!a_sleeper.inBed) {
					a_sleeper.lastSleepLog = Clock::now();
					a_sleeper.sleepLogs = 0;
				}
				// While asleep: log the face's eye values 3 s after lying down and then every 20 s (at most 10 lines a
				// bedtime), to see whether the game holds the eyes closed while they show open on screen.
				if (auto* face = a_actor->GetFaceGenAnimationData();
					face && a_sleeper.sleepLogs < 10 && Seconds(a_sleeper.lastSleepLog) >= (a_sleeper.sleepLogs == 0 ? 3.0f : 20.0f)) {
					a_sleeper.lastSleepLog = Clock::now();
					++a_sleeper.sleepLogs;
					const auto& m = face->modifier3;
					const auto& d = face->modifier1;
					SKSE::log::info("[eyes] {:08X} ({}) asleep: blink left/right final {:.2f}/{:.2f} dialogue {:.2f}/{:.2f} | hold={} stage={} timer={:.2f} expression override={}",
						a_actor->GetFormID(), NameOf(a_actor), m.count > 0 ? m.values[0] : -1.0f, m.count > 1 ? m.values[1] : -1.0f,
						d.count > 0 ? d.values[0] : -1.0f, d.count > 1 ? d.values[1] : -1.0f, face->unk21A,
						static_cast<std::uint32_t>(face->eyesBlinkingStage), face->eyesBlinkingTimer, face->exprOverride);
				}
				a_sleeper.inBed = true;
				a_sleeper.watching = false;
				a_sleeper.closed = false;
				a_sleeper.reopened = 0;
				return;
			}
			if (a_sleeper.inBed) {
				// Getting up (wake / get-up animation) or already standing.
				a_sleeper.inBed = false;
				a_sleeper.watching = true;
				a_sleeper.standing = Clock::time_point{};
			}
			if (!a_sleeper.watching) {
				return;
			}
			if (state == RE::SIT_SLEEP_STATE::kNormal && a_sleeper.standing == Clock::time_point{}) {
				a_sleeper.standing = Clock::now();
			}
			if (a_sleeper.standing != Clock::time_point{} && Seconds(a_sleeper.standing) > kWatchAfterStanding) {
				a_sleeper.watching = false;
				return;
			}
			auto* face = a_actor->GetFaceGenAnimationData();
			if (!face) {
				return;
			}
			const bool closed = BlinkValue(face) >= kClosed;
			if (!closed) {
				a_sleeper.closed = false;
				return;
			}
			if (!a_sleeper.closed) {
				a_sleeper.closed = true;
				a_sleeper.closedSince = Clock::now();
				return;
			}
			if (Seconds(a_sleeper.closedSince) >= kClosedTooLong && a_sleeper.reopened < 5) {
				Reopen(a_actor, face, a_sleeper);
			}
		}

		void Tick()
		{
			g_tickQueued = false;
			{
				std::scoped_lock lock(g_trackLock);
				for (auto id : g_toTrack) {
					g_sleepers.try_emplace(id);
				}
				g_toTrack.clear();
			}
			g_sleepers.try_emplace(0x14);
			for (auto it = g_sleepers.begin(); it != g_sleepers.end();) {
				auto* actor = RE::TESForm::LookupByID<RE::Actor>(it->first);
				if (!actor || actor->IsDead()) {
					it = it->first == 0x14 ? std::next(it) : g_sleepers.erase(it);
					continue;
				}
				if (actor->Is3DLoaded()) {
					Check(actor, it->second);
				}
				++it;
			}
		}

		void Thread()
		{
			for (;;) {
				std::this_thread::sleep_for(std::chrono::milliseconds(250));
				if (g_tickQueued.exchange(true)) {
					continue;
				}
				if (auto* tasks = SKSE::GetTaskInterface()) {
					tasks->AddTask([] { Tick(); });
				} else {
					g_tickQueued = false;
				}
			}
		}
	}

	void Track(RE::Actor* a_actor)
	{
		if (!a_actor) {
			return;
		}
		std::scoped_lock lock(g_trackLock);
		g_toTrack.push_back(a_actor->GetFormID());
	}

	void Install()
	{
		std::thread(Thread).detach();
		SKSE::log::info("[eyes] watching sleepers' eyes after getting up");
	}
}
