#include "PCH.h"

#include "Menu.h"

#include "Camera.h"
#include "Patch.h"
#include "Settings.h"
#include "Spoon.h"

#include "SKSEMenuFramework.h"

namespace Menu
{
	namespace
	{
		namespace ui = ImGuiMCP;

		void __stdcall RenderPage()
		{
			ui::SeparatorText("Bed partner patch");

			switch (Patch::GetState()) {
			case Patch::State::kActive:
				ui::TextWrapped("%s", "Active: patching Sleep In Bed SKSE 1.4.");
				break;
			case Patch::State::kMissing:
				ui::TextWrapped("%s", "Not active: SleepInBedSKSE.dll is not loaded. Install Sleep In Bed SKSE 1.4 (Nexus 189803).");
				return;
			case Patch::State::kWrongVersion:
				ui::TextWrapped("%s", "Not active: this patch only supports Sleep In Bed SKSE 1.4. Your SleepInBedSKSE.dll is a different version, so nothing was changed.");
				return;
			case Patch::State::kHookFailed:
				ui::TextWrapped("%s", "Not active: the hooks could not be installed. See SleepInBedPartner.log.");
				return;
			default:
				ui::TextWrapped("%s", "Not active yet.");
				return;
			}

			int partner = static_cast<int>(Settings::Get().bedPartner);
			if (ui::Combo("Who shares the bed", &partner, "Any follower\0Opposite sex\0Same sex\0\0")) {
				Settings::Edit().bedPartner = partner;
				Settings::Save();
			}
			ui::SetItemTooltip("%s", "Which followers may lie down in the player's bed. Any follower: every follower qualifies. Opposite sex: only followers of the other sex than the player. Same sex: only followers of the player's sex. When more than one qualifies, one is picked at random each time; the others use other free beds nearby. A spouse who shares the bed is not affected.");
			ui::TextWrapped("%s", "Works with \"Followers share the player's bed\" on the Settings page. With that option off, only the spouse shares your bed and this choice does nothing.");

			ui::SeparatorText("Room");
			bool clearRoom = Settings::Get().clearRoom;
			if (ui::Checkbox("Clear the room and close the door", &clearRoom)) {
				Settings::Edit().clearRoom = clearRoom;
				Settings::Save();
			}
			ui::SetItemTooltip("%s", "When you lie down indoors, other NPCs in the room walk out and a follower closes the room door, then goes to bed. If the door is opened again while you are in bed, she gets up and closes it again.");

			bool stay = Settings::Get().stayInBedToTalk;
			if (ui::Checkbox("Followers stay in bed when you talk to them", &stay)) {
				Settings::Edit().stayInBedToTalk = stay;
				Settings::Save();
			}
			ui::SetItemTooltip("%s", "While you lie in bed, talking to a follower who lies in bed no longer makes her get up first: she talks lying down. It works by removing the bed's \"must exit to talk\" flag while you lie in bed (put back when you get up), so meanwhile any NPC in the same kind of bed also talks lying down.");

			ui::SeparatorText("Spooning");
			{
				const bool available = Spoon::DoubleBedAvailable();
				ui::BeginDisabled(!available);
				bool dbl = Settings::Get().spoonDoubleBeds;
				if (ui::Checkbox("Spoon in double beds", &dbl)) {
					Settings::Edit().spoonDoubleBeds = dbl;
					Settings::Save();
				}
				ui::SetItemTooltip("%s", "You and your bed partner get the same spooning pose from Double Bed Spooning - OAR, picked at random each night from the poses ticked below. Someone alone in a double bed sleeps normally.");
				static constexpr std::array<const char*, 3> kPoses{ "Pose: side by side, facing (Position 3)", "Pose: arm around, resting on shoulder (Position 4)", "Pose: on back, facing (Position 6)" };
				ui::BeginDisabled(!dbl);
				for (std::size_t i = 0; i < kPoses.size(); ++i) {
					bool on = (Settings::Get().spoonPoses & (1u << i)) != 0;
					if (ui::Checkbox(kPoses[i], &on)) {
						auto& poses = Settings::Edit().spoonPoses;
						poses = on ? (poses | (1u << i)) : (poses & ~(1u << i));
						Settings::Save();
					}
				}
				ui::EndDisabled();
				ui::EndDisabled();
				if (!available) {
					ui::TextWrapped("%s", Spoon::DoubleBedMissing());
				}
			}
			{
				const bool available = Spoon::SingleBedAvailable();
				ui::BeginDisabled(!available);
				bool single = Settings::Get().shareSingleBeds;
				if (ui::Checkbox("Share single beds and bedrolls", &single)) {
					Settings::Edit().shareSingleBeds = single;
					Settings::Save();
				}
				ui::SetItemTooltip("%s", "When you lie in a single bed or a bedroll, your bed partner lies down next to you, on Spooning of Skyrim's hidden bed spot (its MCM offsets for Partner A are used). Off while Spooning of Skyrim's own spooner spell has partners assigned.");
				ui::BeginDisabled(!single);
				int side = Settings::Get().partnerInFront ? 0 : 1;
				if (ui::Combo("Partner lies", &side, "In front of me (I hold her)\0Behind me (she holds me)\0\0")) {
					Settings::Edit().partnerInFront = side == 0;
					Settings::Save();
				}
				ui::SetItemTooltip("%s", "Single beds and bedrolls: which side of you your bed partner lies on. In front: she lies with her back to you. Behind: she lies against your back.");
				ui::EndDisabled();
				ui::EndDisabled();
				if (!available) {
					ui::TextWrapped("%s", Spoon::SingleBedMissing());
				}
			}

			ui::SeparatorText("Sleepwear: keep on");
			ui::TextWrapped("%s", "In sleepwear mode, Sleep In Bed takes off everything that is not sleepwear. Tick what should stay on.");
			for (const auto& group : Settings::SlotGroups()) {
				bool keep = (Settings::Get().keepSlots & group.mask) != 0;
				if (ui::Checkbox(group.name, &keep)) {
					auto& slots = Settings::Edit().keepSlots;
					slots = keep ? (slots | group.mask) : (slots & ~group.mask);
					Settings::Save();
				}
			}

			ui::SeparatorText("Weapons");
			bool weapons = Settings::Get().unequipWeaponsDressed;
			if (ui::Checkbox("Unequip weapons when sleeping clothed", &weapons)) {
				Settings::Edit().unequipWeaponsDressed = weapons;
				Settings::Save();
			}
			ui::SetItemTooltip("%s", "For \"stay dressed\" in Sleep In Bed: when you or a follower lie in bed with clothes or armor on, weapons, shield and torch are taken off, and put back on when getting up (if \"Put my gear back on\" / \"Put followers' gear back on\" is on). Undress and sleepwear already take weapons off by themselves.");

			ui::SeparatorText("After sleeping");
			bool redressPlayer = Settings::Get().redressPlayer;
			if (ui::Checkbox("Put my gear back on", &redressPlayer)) {
				Settings::Edit().redressPlayer = redressPlayer;
				Settings::Save();
			}
			ui::SetItemTooltip("%s", "On: when you get up, Sleep In Bed puts back the gear it took off (normal behavior). Off: you stay as you are, in sleepwear or undressed, and equip things yourself.");
			bool redressFollowers = Settings::Get().redressFollowers;
			if (ui::Checkbox("Put followers' gear back on", &redressFollowers)) {
				Settings::Edit().redressFollowers = redressFollowers;
				Settings::Save();
			}
			ui::SetItemTooltip("%s", "On: when followers get up, Sleep In Bed puts their gear back on (normal behavior). Off: they stay as they are.");
			int delay = Settings::Get().redressDelay;
			if (ui::SliderInt("Wait before dressing (game minutes)", &delay, 0, 240)) {
				Settings::Edit().redressDelay = delay;
				Settings::Save();
			}
			ui::SetItemTooltip("%s", "0 = gear goes back on as soon as you get up (normal behavior). Otherwise everyone stays in sleepwear for this many game minutes first. In combat, or if anyone dresses themselves meanwhile, it is handled at once.");

			if (REL::Module::IsVR()) {
				return;
			}
			ui::SeparatorText("Camera");
			bool third = Settings::Get().thirdPersonInBed;
			if (ui::Checkbox("Third person while in bed", &third)) {
				Settings::Edit().thirdPersonInBed = third;
				Settings::Save();
			}
			ui::SetItemTooltip("%s", "While you lie in bed, the camera stays in third person, so you can look around the room. If anything switches it to first person, it is switched back (and SleepInBedPartner.log says when).");

			bool freeCam = Settings::Get().freeCameraInBed;
			if (ui::Checkbox(freeCam ? "Free camera in bed: UNLOCKED" : "Free camera in bed: locked", &freeCam)) {
				Settings::Edit().freeCameraInBed = freeCam;
				Settings::Save();
				Camera::FreeCameraSettingChanged();
			}
			ui::SetItemTooltip("%s", "Ticked: every time you lie down, the camera comes loose by itself. The mouse turns it, the movement keys move it, and the Jump key gets you up. Not during an OStim scene (OStim uses its own camera).");
			if (freeCam) {
				ui::TextWrapped("%s", "In bed: mouse turns the camera, movement keys move it, Jump gets you up.");
			}
		}
	}

	void Install()
	{
		if (!SKSEMenuFramework::IsInstalled()) {
			SKSE::log::info("[menu] SKSE Menu Framework not installed, no menu page");
			return;
		}
		SKSEMenuFramework::SetSection("Sleep In Bed");
		SKSEMenuFramework::AddSectionItem("Bed Partner", RenderPage);
		SKSE::log::info("[menu] page added: Sleep In Bed > Bed Partner");
	}
}
