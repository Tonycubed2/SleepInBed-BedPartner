#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Settings
{
	// Who may take the free side of the player's bed.
	enum BedPartner : std::int32_t
	{
		kPartnerAny = 0,
		kPartnerOppositeSex = 1,
		kPartnerSameSex = 2,
	};

	struct Values
	{
		std::int32_t bedPartner{ kPartnerAny };
		bool         thirdPersonInBed{ false };
		bool         freeCameraInBed{ false };  // the camera comes loose every time the player lies down
		bool         redressPlayer{ true };     // put the player's gear back on after sleeping
		bool         redressFollowers{ true };  // put followers' gear back on after sleeping
		std::int32_t redressDelay{ 0 };         // game minutes to stay in sleepwear before the gear goes back on (0 = at once)
		bool         clearRoom{ false };        // NPCs leave the room, a follower closes the door
		std::vector<std::string> notFollowers;  // names Sleep In Bed must not treat as followers (lower case)
		std::vector<std::string> followerFactions;  // "Plugin.esp|0xID": own follower factions of custom followers
		std::uint32_t keepSlots{ 0 };           // sleepwear mode: biped slots kept on (bit n = slot 30+n)
		bool         unequipWeaponsDressed{ false };
		bool         stayInBedToTalk{ false };
		bool         spoonDoubleBeds{ true };        // Double Bed Spooning: player and bed partner get the same pose
		std::uint32_t spoonPoses{ 7 };               // bit 0 = Position 3, bit 1 = Position 4, bit 2 = Position 6
		bool         partnerInFront{ true };         // single beds and bedrolls: partner lies in front of the player (player holds her), else behind
		bool         shareSingleBeds{ false };       // Spooning of Skyrim: bed partner shares single beds and bedrolls       // talking to a follower in bed while the player lies in bed does not make her get up  // "stay dressed": weapons, shield and torch still come off in bed
	};

	const Values& Get();
	Values&       Edit();

	void Load();
	void Save();

	const char* PartnerName(std::int32_t rule);

	// True when this actor's name is on the "not a follower" list.
	bool IsNotFollower(RE::Actor* a_actor);
	// A member of one of the [BedPartner] sFollowerFactions (custom followers with their own follower faction).
	bool IsExtraFollower(RE::Actor* a_actor);

	// Slot groups shown in the menu: name and biped slot mask (bit n = slot 30+n).
	struct SlotGroup
	{
		const char*   name;
		std::uint32_t mask;
	};
	const std::vector<SlotGroup>& SlotGroups();
}
