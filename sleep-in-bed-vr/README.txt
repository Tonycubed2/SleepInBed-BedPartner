Sleep In Bed SKSE 1.4.1 (tonycubed2 build)
==========================================

Based on Sleep In Bed SKSE 1.4 by Elzar125
https://www.nexusmods.com/skyrimspecialedition/mods/189803
License: GPL-3.0 (see GPL-3.0.txt). SKSEMenuFramework.h is MIT (see THIRD-PARTY-SKSEMenuFramework-LICENSE.txt).

What this build adds
--------------------
SKSE Menu > Sleep In Bed > Settings > Followers:
under "Followers share the player's bed" there is a new dropdown, "Who shares the bed":

  Any follower  - every follower qualifies
  Opposite sex  - only followers whose sex is not the player's
  Same sex      - only followers of the player's sex

When more than one follower qualifies, one is picked at random every time you lie down.
The followers not picked go to other free beds nearby, as before.
The dropdown is greyed out while "Followers share the player's bed" is off.
A spouse who shares your bed is not affected by the dropdown.

INI key (written by the menu): [Followers] iBedPartner = 0 any, 1 opposite sex, 2 same sex.

Files changed from the author's 1.4 source
------------------------------------------
include/Settings.h, src/Settings.cpp   new setting iBedPartner
src/Followers.cpp                      random pick among followers that match the choice
src/Menu.cpp                           the dropdown
src/Main.cpp                           new: plugin entry (the author's source package has none)
CMakeLists.txt, CMakePresets.json, vcpkg.json, vcpkg-configuration.json   new: build files
include/SKSEMenuFramework.h            the SKSE Menu Framework header

Build (Developer Command Prompt for VS 2022), one line at a time:
  cd /d C:\dllmaker\SleepInBedSKSE
  cmake --preset vs2022-windows
  cmake --build build --config Release
Result: build\Release\SleepInBedSKSE.dll
