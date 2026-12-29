#ifndef CAT_PROFILE_JSON_H
#define CAT_PROFILE_JSON_H

#include <cJSON.h>

#include <optional>
#include <string>

#include "cat_logic/cat_profile.h"
#include "cat_logic/night_light.h"

std::string ProfileToJson(const CatProfile& profile);

// Changes the fields present in the JSON object and ignores unknown ones. When anything is wrong
// it returns false and leaves the profile as it was.
bool ApplyProfileJson(const std::string& json, CatProfile& profile);

// The caller owns the result.
cJSON* NightLightToJson(const NightLight& light);
// Needs all three fields; nothing when anything is missing or out of range.
std::optional<NightLight> ParseNightLight(const std::string& json);

#endif  // CAT_PROFILE_JSON_H
