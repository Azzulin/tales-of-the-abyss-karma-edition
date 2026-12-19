// The Japanese release (toa_jp): no autosave and the retail title menu so far (autosave.cpp,
// autosave_card.cpp, title_menu.cpp, ng_plus.cpp and title_labels.cpp are USA code, not compiled here).
#include "autosave.h"
#include "autosave_card.h"
#include "title_menu.h"

#include <cstdio>

namespace toa::autosave
{
void install(const std::string &) {}
}

namespace toa::autosave_card
{
bool available() { return false; }
bool slotHoldsOtherSave(const std::filesystem::path &) { return false; }
void install(PS2Runtime &, const std::filesystem::path &)
{
    std::fprintf(stderr, "[autosave-card] Japan: not available yet\n");
}
}

namespace toa::title_menu
{
void install(PS2Runtime &, const std::filesystem::path &) {}
}
