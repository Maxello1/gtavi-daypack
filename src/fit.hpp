#pragma once

#include "menu.hpp"
#include "kerosene_addon.h"

namespace dp {

bool registerFitEditor(const KeroseneApiV1* api, KeroMenu root, Menu& menu);
void forgetFitEditor();

} // namespace dp
