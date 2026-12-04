// SPDX-License-Identifier: MPL-2.0
// Travel and Tingle overhaul: Gonzo's words when he hands Link the Swift Sail at the second Forsaken
// Fortress (travel_tingle.cpp, tower_service), shown in his own talk, one game message box per line.
#pragma once

namespace travel_tingle {

// His monologue (at most 3 lines of ~40 characters per box)
inline constexpr const char* kGonzoLines[4] = {
    "Oi! Hold up there, lad!",
    "Miss Tetra had us take the little ones\nback to the ship. But before she ran off,\nshe pulled me aside...",
    "\"Give this to the kid,\" she says. \"He'll\nnever keep up with us on the open sea\nwith that rag he calls a sail.\"",
    "So here! The finest sail we've got.\nDon't make me regret it, lad!",
};
// Talked to again after the gift
inline constexpr char kGonzoAgainLine[] = "Go on, lad! Miss Tetra's counting on you!";

}  // namespace travel_tingle
