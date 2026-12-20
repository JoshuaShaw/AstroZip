#pragma once

#include "formats.hpp"
// CLI operation identifiers: unset, compress, restore, verify, remove raw, remove archives.
enum Op { NONE, PACK, UNPACK, VERIFY, CLEANRAW, CLEANAZ };
