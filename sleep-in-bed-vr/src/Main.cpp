#include "PCH.h"

// Sleep In Bed SKSE 1.4 by Elzar125 (Nexus 189803, GPL-3.0), with tonycubed2's
// "Who shares the bed" choice (any follower / opposite sex / same sex, random pick).
//
// The author's source package has no plugin entry file, so this one is written from
// what each module needs:
//  - Settings are read first (the log level and every Install() reads them).
//  - Every MinHook detour is created between Detours::Begin() and Detours::Commit().
//  - Undress::Install() registers the co-save, which SKSE only allows during plugin load.
//  - Menu::Install() runs at kPostLoad, when SKSE Menu Framework is loaded for sure.
//  - The Prepare*() functions look up forms, so they wait for kDataLoaded.
//  - The Reset() functions read the state of the loaded game (is the player in bed,
//    who is still undressed), so they run after the game is loaded or started.
//
// Log: Documents\My Games\Skyrim Special Edition\SKSE\SleepInBedSKSE.log (only when logging is on)
// INI: Data\SKSE\Plugins\SleepInBedSKSE.ini

#include "Bed.h"
#include "BedAccess.h"
#include "Campfire.h"
#include "Detours.h"
#include "Followers.h"
#include "Hearthfire.h"
#include "Input.h"
#include "Menu.h"
#include "ScriptedMove.h"
#include "Settings.h"
#include "SleepPackage.h"
#include "Sleepwear.h"
#include "Undress.h"

#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>

#include <string_view>

using namespace std::literals;

SKSEPluginInfo(
	.Version = REL::Version{ 1, 4, 1, 0 },
	.Name = "SleepInBedSKSE"sv,
	.Author = "Elzar125, tonycubed2"sv,
	.StructCompatibility = SKSE::StructCompatibility::Independent,
	.RuntimeCompatibility = SKSE::VersionIndependence::AddressLibrary)

namespace
{
	void OnSKSEMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		if (!a_msg) {
			return;
		}
		switch (a_msg->type) {
		case SKSE::MessagingInterface::kPostLoad:
			Menu::Install();
			break;
		case SKSE::MessagingInterface::kDataLoaded:
			Hearthfire::PrepareCoffin();
			Campfire::PrepareBedroll();
			Undress::PrepareAnimations();
			Sleepwear::Prepare();
			break;
		case SKSE::MessagingInterface::kPostLoadGame:
		case SKSE::MessagingInterface::kNewGame:
			Followers::Reset();
			Undress::Reset();
			Sleepwear::Reset();
			break;
		default:
			break;
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);

	Settings::Load();
	Settings::ApplyLogLevel();
	SKSE::log::info("Sleep In Bed SKSE 1.4.1 loading; game runtime {}", REL::Module::get().version().string());
	Settings::LogSummary();

	if (!Detours::Begin()) {
		return false;
	}
	Bed::Install();
	BedAccess::Install();
	ScriptedMove::Install();
	SleepPackage::Install();
	if (!Detours::Commit()) {
		return false;
	}

	Input::Install();
	Undress::Install();
	Followers::Install();

	auto* messaging = SKSE::GetMessagingInterface();
	if (!messaging || !messaging->RegisterListener(OnSKSEMessage)) {
		SKSE::log::critical("Could not register the SKSE messaging listener");
		return false;
	}

	SKSE::log::info("Loaded");
	return true;
}
