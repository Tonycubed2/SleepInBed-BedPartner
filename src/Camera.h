#pragma once

namespace Camera
{
	// While the player lies in bed:
	// - keep the camera in third person (option "Third person while in bed"),
	// - with option "Free camera in bed" on: the camera comes loose by itself every time the player lies down
	//   (mouse turns it, movement keys move it; the Jump key gets the player up). Not during an OStim scene,
	//   and not while the Sleep/Wait Menu is open (with the free camera on the game steps sleep every frame).
	// Logs every camera state change so it shows what switched the view.
	void Install();

	// True while the player lies in bed.
	bool PlayerInBed();

	// The "Free camera in bed" checkbox was changed: turn the free camera on or off now if the player lies in bed.
	void FreeCameraSettingChanged();
}
