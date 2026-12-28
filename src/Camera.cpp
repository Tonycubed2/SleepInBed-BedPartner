#include "PCH.h"

#include "Camera.h"

#include "Settings.h"

namespace Camera
{
	namespace
	{
		std::atomic<bool> g_tickQueued{ false };
		std::atomic<bool> g_inBed{ false };

		bool         g_freeByUs = false;    // the free camera is on because of this mod
		bool         g_autoDone = false;    // the free camera was already turned on (or skipped) for this time in bed
		int          g_lyingTicks = 0;      // 100 ms ticks since the player lay down
		bool         g_lying = false;
		std::int32_t g_lastState = -1;
		int          g_forced = 0;
		bool         g_inputSinkAdded = false;

		constexpr int kFreeCameraDelayTicks = 15;  // 1.5 s: lets the lie-down animation finish

		// The free camera is kept off while the Sleep/Wait Menu is open. Reason (SkyrimSE.exe 1.6.1170):
		// Main::Update (ID 36581) checks the camera first. With the free camera on it calls the free-camera player
		// update (ID 40450) every frame, even while the game is paused, and that update calls the player's sleep step
		// (ID 40485, 900 game seconds) on every frame while the player is sleeping or waiting (player +0xBE1 bit 4).
		// Normally the Sleep/Wait Menu alone paces sleep (1 game hour per real second). With the free camera on in
		// bed, 8 hours of sleep went by in about 3 seconds (Snapshot SleepTiming: every step came from ID 40450).
		// The plain game never has the free camera on while sleeping, so it is turned off when the menu opens and
		// comes back 1.5 s after the menu closes if the player is still lying in bed.
		bool g_heldForSleepMenu = false;

		bool SleepMenuOpen()
		{
			auto* ui = RE::UI::GetSingleton();
			return ui && ui->IsMenuOpen(RE::SleepWaitMenu::MENU_NAME);
		}

		// Sleep In Bed gets the player up as soon as there is movement input. While the free camera is on,
		// the movement keys move the camera, so any movement input left for the player is cleared first.
		using PlayerUpdateFn = void(RE::PlayerCharacter*, float);
		REL::Relocation<PlayerUpdateFn> g_playerUpdate;
		int g_inputCleared = 0;

		void PlayerUpdate(RE::PlayerCharacter* a_player, float a_delta)
		{
			if (g_freeByUs) {
				if (auto* controls = RE::PlayerControls::GetSingleton()) {
					auto& move = controls->data.moveInputVec;
					if (move.x != 0.0f || move.y != 0.0f) {
						move.x = 0.0f;
						move.y = 0.0f;
						if (++g_inputCleared <= 3) {
							SKSE::log::info("[camera] free camera: movement keys kept from getting the player out of bed ({})", g_inputCleared);
						}
					}
				}
			}
			g_playerUpdate(a_player, a_delta);
		}

		const char* StateName(std::int32_t a_id)
		{
			switch (a_id) {
			case RE::CameraStates::kFirstPerson:
				return "first person";
			case RE::CameraStates::kAutoVanity:
				return "auto vanity";
			case RE::CameraStates::kVATS:
				return "VATS";
			case RE::CameraStates::kFree:
				return "free";
			case RE::CameraStates::kIronSights:
				return "iron sights";
			case RE::CameraStates::kFurniture:
				return "furniture";
			case RE::CameraStates::kPCTransition:
				return "transition";
			case RE::CameraStates::kTween:
				return "tween";
			case RE::CameraStates::kAnimated:
				return "animated";
			case RE::CameraStates::kThirdPerson:
				return "third person";
			case RE::CameraStates::kMount:
				return "mount";
			case RE::CameraStates::kBleedout:
				return "bleedout";
			case RE::CameraStates::kDragon:
				return "dragon";
			default:
				return "?";
			}
		}

		std::int32_t CurrentState(RE::PlayerCamera* a_camera)
		{
			auto* state = a_camera ? a_camera->currentState.get() : nullptr;
			return state ? static_cast<std::int32_t>(state->id) : -1;
		}

		// OStim puts everyone in a scene in its excitement faction (OStim.esp 0xD93) and has its own camera.
		bool InOStimScene(RE::PlayerCharacter* a_player)
		{
			static RE::TESFaction* faction = nullptr;
			static bool            looked = false;
			if (!looked) {
				looked = true;
				if (auto* handler = RE::TESDataHandler::GetSingleton()) {
					faction = handler->LookupForm<RE::TESFaction>(0xD93, "OStim.esp"sv);
				}
			}
			return faction && a_player->IsInFaction(faction);
		}

		// The free camera moves at the game's fFreeCameraTranslationSpeed:Camera. In bed it is used for small
		// moves around the bed, so it runs at half that speed while this mod has it on.
		float g_savedSpeed = -1.0f;

		RE::Setting* FreeCameraSpeed()
		{
			auto* ini = RE::INISettingCollection::GetSingleton();
			return ini ? ini->GetSetting("fFreeCameraTranslationSpeed:Camera") : nullptr;
		}

		void SlowSpeed()
		{
			auto* speed = FreeCameraSpeed();
			if (!speed || g_savedSpeed >= 0.0f) {
				if (!speed) {
					SKSE::log::info("[camera] fFreeCameraTranslationSpeed:Camera not found: free camera speed unchanged");
				}
				return;
			}
			g_savedSpeed = speed->data.f;
			speed->data.f = g_savedSpeed * 0.5f;
			SKSE::log::info("[camera] free camera speed {} -> {} (half)", g_savedSpeed, speed->data.f);
		}

		void RestoreSpeed()
		{
			if (g_savedSpeed < 0.0f) {
				return;
			}
			if (auto* speed = FreeCameraSpeed()) {
				speed->data.f = g_savedSpeed;
			}
			g_savedSpeed = -1.0f;
		}

		// The game does not refresh the crosshair while the free camera is on, so the activate prompt from the moment
		// the player lay down ("Talk  <name>") stayed on screen, even after that NPC had left. Clear it: the HUD's own
		// SetCrosshairTarget with no target, and the crosshair pick, so E cannot activate that old target from bed.
		void ClearCrosshairPrompt()
		{
			if (auto* pick = RE::CrosshairPickData::GetSingleton()) {
#if defined(EXCLUSIVE_SKYRIM_FLAT)
				pick->target.reset();
				pick->targetActor.reset();
#else
				for (auto& t : pick->target) {
					t.reset();
				}
				for (auto& t : pick->targetActor) {
					t.reset();
				}
#endif
			}
			if (auto* tasks = SKSE::GetTaskInterface()) {
				tasks->AddUITask([] {
					auto* ui = RE::UI::GetSingleton();
					auto  hud = ui ? ui->GetMenu(RE::HUDMenu::MENU_NAME) : nullptr;
					if (!hud || !hud->uiMovie) {
						return;
					}
					// Only the first six arguments: the HUD shows the "WEIGHT / VALUE" bar for any of aWeight, aCost and
					// aFieldValue that is not undefined, so passing 0 for them put "0 WEIGHT 0 VALUE 0" on screen.
					RE::GFxValue args[6];
					args[0] = false;  // abActivate
					args[1] = "";     // aName
					args[2] = false;  // abShowButton
					args[3] = false;  // abTextOnly
					args[4] = false;  // abFavorMode
					args[5] = true;   // abShowCrosshair
					const bool ok = hud->uiMovie->Invoke("_root.HUDMovieBaseInstance.SetCrosshairTarget", nullptr, args, 6);
					SKSE::log::info("[camera] activate prompt cleared for the free camera: {}", ok ? "done" : "the HUD has no SetCrosshairTarget");
				});
			}
		}

		// The free camera was turned on by us during this bedtime. When the game takes the player out of bed itself
		// (after sleeping), it switches to the furniture camera and afterwards back to the camera before it: the free
		// camera, which then nobody turns off and the movement keys move it instead of the player.
		bool g_freeThisBedtime = false;
		int  g_freeWatchTicks = -1;  // ticks left to watch for the free camera coming back after getting up

		void FreeOn(RE::PlayerCamera* a_camera, const char* a_why)
		{
			if (a_camera->IsInFreeCameraMode()) {
				return;
			}
			g_inputCleared = 0;
			SlowSpeed();
			a_camera->ToggleFreeCameraMode(false);
			g_freeByUs = a_camera->IsInFreeCameraMode();
			if (!g_freeByUs) {
				RestoreSpeed();
			} else {
				g_freeThisBedtime = true;
			}
			SKSE::log::info("[camera] free camera turned on ({}): {}", a_why, g_freeByUs ? "on" : "did not switch");
			if (g_freeByUs) {
				ClearCrosshairPrompt();
			}
		}

		void FreeOff(RE::PlayerCamera* a_camera, const char* a_why)
		{
			if (!g_freeByUs) {
				return;
			}
			g_freeByUs = false;
			if (a_camera->IsInFreeCameraMode()) {
				a_camera->ToggleFreeCameraMode(false);
				SKSE::log::info("[camera] free camera turned off ({})", a_why);
			}
			RestoreSpeed();
		}

		void GetUp()
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* camera = RE::PlayerCamera::GetSingleton();
			if (!player || !camera || !g_freeByUs) {
				return;
			}
			FreeOff(camera, "Jump key: getting up");
			g_freeThisBedtime = false;  // turned off by us: nothing to watch for after getting up
			auto* process = player->GetActorRuntimeData().currentProcess;
			if (!process) {
				return;
			}
			if (auto furniture = process->GetOccupiedFurniture().get(); furniture) {
				furniture->ActivateRef(player, 0, nullptr, 1, false);
			}
		}

		// While the free camera is on in bed, the Jump key gets the player up.
		class InputSink final : public RE::BSTEventSink<RE::InputEvent*>
		{
		public:
			static InputSink* Get()
			{
				static InputSink sink;
				return &sink;
			}

			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				if (!a_event || !g_freeByUs) {
					return RE::BSEventNotifyControl::kContinue;
				}
				auto* ui = RE::UI::GetSingleton();
				if (ui && ui->GameIsPaused()) {
					return RE::BSEventNotifyControl::kContinue;
				}
				for (auto* event = *a_event; event; event = event->next) {
					auto* button = event->AsButtonEvent();
					if (!button || !button->IsDown()) {
						continue;
					}
					if (IsJumpKey(button)) {
						if (auto* tasks = SKSE::GetTaskInterface()) {
							tasks->AddTask([] { GetUp(); });
						}
						break;
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}

		private:
			static bool IsJumpKey(RE::ButtonEvent* a_button)
			{
				auto* controls = RE::ControlMap::GetSingleton();
				auto* events = RE::UserEvents::GetSingleton();
				if (!controls || !events) {
					return false;
				}
				const auto device = a_button->GetDevice();
				if (device != RE::INPUT_DEVICE::kKeyboard && device != RE::INPUT_DEVICE::kGamepad) {
					return false;
				}
				const auto key = controls->GetMappedKey(events->jump, device);
				return key != RE::ControlMap::kInvalid && key == a_button->GetIDCode();
			}
		};

		// While the player lies in bed, subtitles are hidden: the game's general subtitles (people talking nearby) and its
		// dialogue subtitles (a bard's song shows as dialogue). The player's settings come back when he gets up.
		// Both live in SkyrimPrefs.ini: bGeneralSubtitles:Interface and bDialogueSubtitles:Interface.
		constexpr const char* kSubtitleSettings[] = { "bGeneralSubtitles:Interface", "bDialogueSubtitles:Interface" };
		int                   g_savedSubs[2] = { -1, -1 };  // -1 = not changed by us

		RE::Setting* SubtitleSetting(const char* a_name)
		{
			if (auto* prefs = RE::INIPrefSettingCollection::GetSingleton()) {
				if (auto* s = prefs->GetSetting(a_name)) {
					return s;
				}
			}
			auto* ini = RE::INISettingCollection::GetSingleton();
			return ini ? ini->GetSetting(a_name) : nullptr;
		}

		// Removes the subtitle line on screen (the HUD's own HideSubtitle). Logged the first time, and whenever the
		// result changes, so the log shows whether this HUD has that function.
		int g_lastClearResult = -1;

		void ClearSubtitleLine(const char* a_when)
		{
			auto* tasks = SKSE::GetTaskInterface();
			if (!tasks) {
				return;
			}
			std::string when = a_when;
			tasks->AddUITask([when] {
				auto* ui = RE::UI::GetSingleton();
				auto  hud = ui ? ui->GetMenu(RE::HUDMenu::MENU_NAME) : nullptr;
				if (!hud || !hud->uiMovie) {
					return;
				}
				const bool ok = hud->uiMovie->Invoke("_root.HUDMovieBaseInstance.HideSubtitle", nullptr, nullptr, 0);
				if (static_cast<int>(ok) != g_lastClearResult) {
					g_lastClearResult = ok ? 1 : 0;
					SKSE::log::info("[subtitles] subtitle line cleared ({}): {}", when, ok ? "done" : "the HUD has no HideSubtitle");
				}
			});
		}

		void HideSubtitles()
		{
			for (int i = 0; i < 2; ++i) {
				auto* s = SubtitleSetting(kSubtitleSettings[i]);
				if (!s || g_savedSubs[i] >= 0) {
					continue;
				}
				g_savedSubs[i] = s->data.b ? 1 : 0;
				s->data.b = false;
				SKSE::log::info("[subtitles] {} hidden while in bed (was {})", kSubtitleSettings[i], g_savedSubs[i] ? "on" : "off");
			}
			ClearSubtitleLine("lying down");
		}

		void RestoreSubtitles()
		{
			for (int i = 0; i < 2; ++i) {
				if (g_savedSubs[i] < 0) {
					continue;
				}
				if (auto* s = SubtitleSetting(kSubtitleSettings[i])) {
					s->data.b = g_savedSubs[i] == 1;
				}
				SKSE::log::info("[subtitles] {} back to {} (out of bed)", kSubtitleSettings[i], g_savedSubs[i] ? "on" : "off");
				g_savedSubs[i] = -1;
			}
		}

		// After getting up: once a second for 10 s, what can hold the player in place (controls switched off, still
		// in furniture, AI driven, camera state), and whether he moves.
		int          g_upWatchTicks = 0;
		RE::NiPoint3 g_upLastPos{};

		void LogAfterGettingUp(RE::PlayerCharacter* a_player, RE::PlayerCamera* a_camera)
		{
			auto*      controls = RE::ControlMap::GetSingleton();
			const auto pos = a_player->GetPosition();
			auto       furn = a_player->GetOccupiedFurniture().get();
			const auto flags = controls ? controls->GetRuntimeData().enabledControls.underlying() : 0u;
			SKSE::log::info("[getup] pos ({:.0f}, {:.0f}, {:.0f}) moved {:.0f} | controls {:08X} movement {} looking {} | sit/sleep {} | furniture {:08X} | AI enabled {} | camera {} | free camera {}",
				pos.x, pos.y, pos.z, pos.GetDistance(g_upLastPos), flags, controls && controls->IsMovementControlsEnabled(), controls && controls->IsLookingControlsEnabled(),
				static_cast<int>(a_player->AsActorState()->GetSitSleepState()), furn ? furn->GetFormID() : 0, a_player->IsAIEnabled(),
				StateName(CurrentState(a_camera)), a_camera->IsInFreeCameraMode());
			g_upLastPos = pos;
		}

		// Turns the free camera off as soon as the Sleep/Wait Menu opens (the 100 ms watch below does it too).
		class MenuSink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
		{
		public:
			static MenuSink* Get()
			{
				static MenuSink sink;
				return &sink;
			}

			RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
			{
				if (a_event && a_event->opening && a_event->menuName == RE::SleepWaitMenu::MENU_NAME && g_freeByUs) {
					if (auto* tasks = SKSE::GetTaskInterface()) {
						tasks->AddTask([] {
							auto* camera = RE::PlayerCamera::GetSingleton();
							if (camera && g_freeByUs) {
								FreeOff(camera, "Sleep/Wait Menu opened: with the free camera on the game runs a sleep step every frame");
								if (Settings::Get().freeCameraInBed) {
									g_heldForSleepMenu = true;
								}
							}
						});
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
		bool g_menuSinkAdded = false;

		void Tick()
		{
			g_tickQueued = false;
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* camera = RE::PlayerCamera::GetSingleton();
			if (!player || !camera) {
				return;
			}
			if (!g_menuSinkAdded) {
				if (auto* ui = RE::UI::GetSingleton()) {
					ui->AddEventSink<RE::MenuOpenCloseEvent>(MenuSink::Get());
					g_menuSinkAdded = true;
					SKSE::log::info("[camera] Sleep/Wait Menu watch added (free camera off while it is open)");
				}
			}
			if (!g_inputSinkAdded) {
				if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
					input->AddEventSink(InputSink::Get());
					g_inputSinkAdded = true;
				}
			}
			const bool lying = player->AsActorState()->GetSitSleepState() == RE::SIT_SLEEP_STATE::kIsSleeping;
			g_inBed = lying;
			if (g_freeByUs && !camera->IsInFreeCameraMode()) {
				g_freeByUs = false;  // something else (the console, another mod) switched it back
				RestoreSpeed();
			}
			if (!lying) {
				FreeOff(camera, "the player got up");
				if (g_lying) {
					ClearSubtitleLine("getting up");  // a line left from while in bed does not stay on screen
				}
				RestoreSubtitles();
				// The game puts the free camera back a moment after the furniture camera ends, so this keeps watching
				// for 10 s after the player is standing, not just the first tick.
				if (g_freeThisBedtime && player->AsActorState()->GetSitSleepState() == RE::SIT_SLEEP_STATE::kNormal) {
					if (g_freeWatchTicks < 0) {
						g_freeWatchTicks = 100;
					}
					if (camera->IsInFreeCameraMode()) {
						camera->ToggleFreeCameraMode(false);
						RestoreSpeed();
						g_freeThisBedtime = false;
						g_freeWatchTicks = -1;
						SKSE::log::info("[camera] the free camera came back after getting out of bed: turned off, you control the player again");
					} else if (--g_freeWatchTicks <= 0) {
						g_freeThisBedtime = false;
						g_freeWatchTicks = -1;
					}
				}
				if (g_lying) {
					SKSE::log::info("[camera] player got up; camera in {}; forced back to third person {} time(s) while in bed", StateName(CurrentState(camera)), g_forced);
					g_upWatchTicks = 100;  // watch the player for 10 s after getting up
				}
				if (g_upWatchTicks > 0) {
					if (g_upWatchTicks-- % 10 == 0) {
						LogAfterGettingUp(player, camera);
					}
				}
				g_lying = false;
				g_heldForSleepMenu = false;
				g_lastState = -1;
				g_forced = 0;
				g_lyingTicks = 0;
				g_autoDone = false;
				return;
			}
			const auto state = CurrentState(camera);
			if (!g_lying) {
				g_lying = true;
				HideSubtitles();
				SKSE::log::info("[camera] player lies in bed; camera in {} (third person in bed: {}, free camera in bed: {})", StateName(state), Settings::Get().thirdPersonInBed, Settings::Get().freeCameraInBed);
			} else if (state != g_lastState) {
				SKSE::log::info("[camera] in bed: camera {} -> {}", StateName(g_lastState), StateName(state));
			}
			g_lastState = state;
			++g_lyingTicks;
			if (g_lyingTicks % 10 == 0) {
				ClearSubtitleLine("in bed");  // once a second: a line that came in anyway is taken off
			}

			const bool ostim = InOStimScene(player);
			const bool sleepMenu = SleepMenuOpen();
			if (sleepMenu) {
				if (g_freeByUs) {
					FreeOff(camera, "Sleep/Wait Menu open: with the free camera on the game runs a sleep step every frame");
				}
				if (Settings::Get().freeCameraInBed && !g_heldForSleepMenu) {
					g_heldForSleepMenu = true;
				}
			} else if (g_heldForSleepMenu) {
				g_heldForSleepMenu = false;
				g_autoDone = false;
				g_lyingTicks = 0;  // the free camera comes back after 1.5 s if the player still lies in bed
				SKSE::log::info("[camera] Sleep/Wait Menu closed while in bed: free camera comes back in 1.5 s if you are still lying down");
			}
			if (ostim) {
				FreeOff(camera, "an OStim scene started, OStim uses its own camera");
			} else if (!sleepMenu && Settings::Get().freeCameraInBed && !g_autoDone && g_lyingTicks >= kFreeCameraDelayTicks) {
				g_autoDone = true;
				FreeOn(camera, "free camera in bed");
			}

			if (Settings::Get().thirdPersonInBed && !g_freeByUs && !ostim && camera->IsInFirstPerson()) {
				camera->ForceThirdPerson();
				++g_forced;
				if (g_forced <= 10) {
					SKSE::log::info("[camera] in bed: something switched to first person, forced back to third person ({})", g_forced);
				}
			}
		}

		void Thread()
		{
			for (;;) {
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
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

	bool PlayerInBed()
	{
		return g_inBed;
	}

	void FreeCameraSettingChanged()
	{
		if (auto* tasks = SKSE::GetTaskInterface()) {
			tasks->AddTask([] {
				auto* player = RE::PlayerCharacter::GetSingleton();
				auto* camera = RE::PlayerCamera::GetSingleton();
				if (!player || !camera) {
					return;
				}
				const bool lying = player->AsActorState()->GetSitSleepState() == RE::SIT_SLEEP_STATE::kIsSleeping;
				if (!Settings::Get().freeCameraInBed) {
					FreeOff(camera, "option turned off");
				} else if (lying && !InOStimScene(player)) {
					g_autoDone = true;
					FreeOn(camera, "option turned on while in bed");
				}
			});
		}
	}

	void Install()
	{
		if (REL::Module::IsVR()) {
			SKSE::log::info("[camera] Skyrim VR: the bed camera options do not apply (VR is always first person)");
			return;
		}
		REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_PlayerCharacter[0] };
		g_playerUpdate = REL::Relocation<PlayerUpdateFn>{ vtbl.write_vfunc(0xAD, PlayerUpdate) };
		SKSE::log::info("[camera] player update hooked (movement keys move the free camera instead of getting up)");
		std::thread(Thread).detach();
		SKSE::log::info("[camera] bed camera watch started");
	}
}
