#include <Geode/Geode.hpp>
#include "hooks/GameplayHooks.hpp"

using namespace geode::prelude;

$on_mod(Loaded) {
    log::info("FLUX loaded successfully!");
}
