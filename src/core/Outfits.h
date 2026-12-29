#pragma once
// The outfit folders of an installation, which the game lists in every mode
// (its src/game/Outfits.h describes them):
//
//   BIO/Enemy/outfits/<chris|jill|rebecca>/<id>/outfit.json + MODEL.EMD
//
// Every release's player models go there when it is imported, the stock ones as
// "Classic"; players add their own.

#include "core/Types.h"

#include <string>
#include <vector>

namespace re1 {

// The folder names, in the order the game lists the characters.
constexpr int kOutfitCharacters = 3;
const char* outfitCharacter(int character);

std::string outfitsDir(const std::string& root);                 // <root>/BIO/Enemy/outfits
std::string outfitDir(const std::string& root, int character, const std::string& id);

enum class OutfitRelease { Pc, DirectorsCut, Saturn, All };

// Copies the player models of a release that is already installed under `root`.
// An outfit.json that is there is kept: it may have been edited. The first time
// it always does every release, because the game stops looking for models
// elsewhere once the folder exists. Returns how many models were written.
// `onlyMissing` leaves the ones that are there alone.
int installReleaseOutfits(const std::string& root, OutfitRelease release,
                          const Progress& progress, bool onlyMissing = false);

// Whether `id` is a release's outfit, installed or not. Those stay: only the
// player's own can be removed, and theirs never take one of these names.
bool isReleaseOutfit(int character, const std::string& id);

// Reads a model the player picked - a PC or PlayStation .EMD, or a Saturn one,
// which is converted - into what the game takes for `character`. Any character's
// model will do: see completePlayerModel.
bool readOutfitModel(const std::string& root, int character, const std::string& path,
                     std::vector<uint8_t>* emd, std::string* error);

// Adds it under `name` (UTF-8). `id` receives the folder's name.
bool addOutfit(const std::string& root, int character, const std::string& name,
               const std::vector<uint8_t>& emd, std::string* id, std::string* error);

// Deletes an outfit the player added, and its HD skin.
bool removeOutfit(const std::string& root, int character, const std::string& id,
                  std::string* error);

}  // namespace re1
