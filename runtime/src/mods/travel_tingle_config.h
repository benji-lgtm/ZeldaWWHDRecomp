// SPDX-License-Identifier: MPL-2.0
// Travel and Tingle overhaul (docs/travel-tingle.md): every tunable in one place.
// Prices are in Rupees; factors multiply the game's own values.
#pragma once
#include <cstdint>

namespace travel_tingle::config {

// Tingle's shop at Tingle Tower
inline constexpr uint16_t kPriceQuickLoad = 800;     // Cannon tier 1
inline constexpr uint16_t kPriceHeavyShells = 2000;  // Cannon tier 2 (needs tier 1)
inline constexpr uint16_t kPriceMagic = 1500;        // Magic efficiency
inline constexpr uint16_t kPriceCompass = 2500;      // Tingle's Compass

// Windfall auction: Tingle's Compass is the lot the Swift Sail had (decided 2026-12-03)
inline constexpr uint16_t kAuctionCompassStartBid = 500;

// Cannon tier 1 (Quick-Load)
inline constexpr float kReloadFactor = 0.5f;     // reload wait times this
inline constexpr float kShotSpeedFactor = 1.3f;  // the shot's launch speed times this (it flies further)
// Cannon tier 2 (Heavy Shells)
inline constexpr float kSplashFactor = 2.0f;     // explosion radius
inline constexpr int kDamageFactor = 2;          // hits a platform, gunboat, Gyorg or Big Octo takes from one shell

// Magic efficiency: spending is multiplied by this (gains are never changed)
inline constexpr int kMagicNumerator = 1, kMagicDenominator = 2;

// Tingle's Compass: the HUD ping
inline constexpr float kCompassRange = 3000.0f;       // starts pinging inside this distance (game units)
inline constexpr float kCompassSlowPeriod = 2.0f;     // seconds between pings at the edge of the range
inline constexpr float kCompassFastPeriod = 0.35f;    // seconds between pings right at the spot
inline constexpr bool kCompassTreasureTier = false;   // second tier: every closed chest pings, not only heart-piece chests

}  // namespace travel_tingle::config
