#ifndef CAT_STORAGE_H
#define CAT_STORAGE_H

#include "cat_logic/cat_profile.h"

namespace cat_storage {

CatProfile LoadProfile();

// Returns false when the flash did not keep the new values.
bool SaveProfile(const CatProfile& profile);

// Erases everything the device has stored, including Wi-Fi and paired phones, and restarts.
// Returns at once so that a pending reply can still be sent.
void FactoryReset();

}  // namespace cat_storage

#endif  // CAT_STORAGE_H
