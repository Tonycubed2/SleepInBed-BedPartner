#pragma once

namespace Patch
{
	enum class State
	{
		kNotInstalled,
		kActive,
		kMissing,
		kWrongVersion,
		kHookFailed,
	};

	// Hooks three functions inside SleepInBedSKSE.dll 1.4. Call once all SKSE plugins are loaded.
	void  Install();
	State GetState();

	// Sends a follower to a bed through Sleep In Bed's own Assign (undress, package, tracking).
	void SendToBed(RE::Actor* a_actor, RE::TESObjectREFR* a_bed);

	// Sleep In Bed's sleepwear outfit for this actor contains a_armor (false when the patch is not active).
	bool IsSleepwear(RE::Actor* a_actor, RE::TESObjectARMO* a_armor);

	// The actor's gear is still to be put back by this patch ("Wait before dressing", or an OStim scene). Main thread.
	bool DressPending(RE::FormID a_actor);

	// The actor is in an OStim scene (OStim.esp 0xD93).
	bool InOStim(RE::Actor* a_actor);

	// Before a save is loaded (or a new game starts): pending "wait before dressing" timers are dropped.
	void OnLoadingGame();
}
