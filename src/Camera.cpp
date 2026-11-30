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
			}
			SKSE::log::info("[camera] free camera turned on ({}): {}", a_why, g_freeByUs ? "on" : "did not switch");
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

		void Tick()
		{
			g_tickQueued = false;
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* camera = RE::PlayerCamera::GetSingleton();
			if (!player || !camera) {
				return;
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
					SKSE::log::info("[camera] player got up; camera in {}; forced back to third person {} time(s) while in bed", StateName(CurrentState(camera)), g_forced);
				}
				g_lying = false;
				g_lastState = -1;
				g_forced = 0;
				g_lyingTicks = 0;
				g_autoDone = false;
				return;
			}
			const auto state = CurrentState(camera);
			if (!g_lying) {
				g_lying = true;
				SKSE::log::info("[camera] player lies in bed; camera in {} (third person in bed: {}, free camera in bed: {})", StateName(state), Settings::Get().thirdPersonInBed, Settings::Get().freeCameraInBed);
			} else if (state != g_lastState) {
				SKSE::log::info("[camera] in bed: camera {} -> {}", StateName(g_lastState), StateName(state));
			}
			g_lastState = state;
			++g_lyingTicks;

			const bool ostim = InOStimScene(player);
			if (ostim) {
				FreeOff(camera, "an OStim scene started, OStim uses its own camera");
			} else if (Settings::Get().freeCameraInBed && !g_autoDone && g_lyingTicks >= kFreeCameraDelayTicks) {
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
