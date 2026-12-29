#ifndef CAT_PROFILE_JSON_H
#define CAT_PROFILE_JSON_H

#include <string>

#include "cat_logic/cat_profile.h"

std::string ProfileToJson(const CatProfile& profile);

// Changes the fields present in the JSON object and ignores unknown ones. When anything is wrong
// it returns false and leaves the profile as it was.
bool ApplyProfileJson(const std::string& json, CatProfile& profile);

#endif  // CAT_PROFILE_JSON_H
