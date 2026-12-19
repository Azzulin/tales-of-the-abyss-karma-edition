// The Japanese release's build of save_import.cpp: its names and game code come from region_jp.h, and the format code gets its own
// namespace, so the two releases' inline constants never mix in one program.
#include "region/region_jp.h"

#define toasave toasave_jp
#define TOA_SAVE_IMPORT_JP
#include "save_import.cpp"
