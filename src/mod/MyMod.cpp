// SPDX-License-Identifier: GPL-3.0-only

#include "mod/MyMod.h"

#include "ll/api/mod/RegisterHelper.h"
#include "ll/api/input/KeyRegistry.h"
#include "ll/api/memory/Hook.h"
#include "mc/client/options/IOptionRegistry.h"
#include "mc/locale/I18nImpl.h"
#include "mc/options/option_types/IntOption.h"
#include "mc/options/option_types/OptionID.h"


namespace my_mod {

namespace {
constexpr std::string_view LabelKey = "key.vibrant-toggle.toggle_vibrant_visuals_y";
using PlainTranslation = std::string (I18nImpl::*)(
    std::string const&, std::shared_ptr<Localization const> const
);
using FormattedTranslation = std::string (I18nImpl::*)(
    std::string const&, std::vector<std::string> const&, std::shared_ptr<Localization const> const
);

LL_TYPE_INSTANCE_HOOK(
    PlainLabelHook, ll::memory::HookPriority::Normal, I18nImpl,
    static_cast<PlainTranslation>(&I18nImpl::$get), std::string,
    std::string const& id, std::shared_ptr<Localization const> const locale
) {
    if (id == LabelKey) return "Vibrant Toggle";
    return origin(id, locale);
}

LL_TYPE_INSTANCE_HOOK(
    FormattedLabelHook, ll::memory::HookPriority::Normal, I18nImpl,
    static_cast<FormattedTranslation>(&I18nImpl::$get), std::string,
    std::string const& id, std::vector<std::string> const& params,
    std::shared_ptr<Localization const> const locale
) {
    if (id == LabelKey) return "Vibrant Toggle";
    return origin(id, params, locale);
}

using LabelHooks = ll::memory::HookRegistrar<PlainLabelHook, FormattedLabelHook>;
std::unique_ptr<LabelHooks> labelHooks;
} // namespace

MyMod& MyMod::getInstance() {
    static MyMod instance;
    return instance;
}

bool MyMod::load() {
    getSelf().getLogger().info("Vibrant Toggle loaded (LeviLamina Client 26.60.0).");
    // Register before Minecraft builds the default keyboard mappings/input handlers.
    auto& key = ll::input::KeyRegistry::getInstance().getOrCreateKey(
        "toggle_vibrant_visuals_y", {'Y'}, true, ll::mod::NativeMod::current()
    );
    // LL invalidates a mod's handles on disable and does not recreate them on enable.
    if (!key.isValid()) {
        getSelf().getLogger().error("Restart Minecraft to re-enable Vibrant Toggle.");
        return false;
    }
    key.registerButtonDownHandler([this](FocusImpact, IClientInstance& client) {
        if (!mEnabled) return;
        getSelf().getLogger().info("Y toggle received: screen={}, gameplayInput={}",
                                  client.getScreenName(), client.isInGameInputEnabled());
        if (client.getLocalPlayer() && client.isInGameInputEnabled()) {
            toggleVibrantVisuals(client);
        }
    });
    return true;
}

bool MyMod::enable() {
    if (mEnabled) return true;
    auto& key = ll::input::KeyRegistry::getInstance().getOrCreateKey(
        "toggle_vibrant_visuals_y", {'Y'}, true, ll::mod::NativeMod::current()
    );
    if (!key.isValid()) {
        getSelf().getLogger().error("Restart Minecraft to re-enable Vibrant Toggle.");
        return false;
    }
    // Resolve only this action's label at lookup time, including after language
    // changes/resource reloads. Keep its ID so saved bindings are preserved.
    labelHooks = std::make_unique<LabelHooks>();
    mEnabled = true;
    getSelf().getLogger().info("Press Y in game to toggle Vibrant Visuals.");
    return true;
}

bool MyMod::disable() {
    mEnabled = false;
    labelHooks.reset();
    // LL's KeyRegistry removes this mod's callbacks when it is disabled.
    return true;
}

void MyMod::toggleVibrantVisuals(IClientInstance& client) {
    auto& logger = getSelf().getLogger();
    auto& options = client.getOptions();
    auto current = options.getGraphicsMode();
    if (current == GraphicsMode::RayTraced) {
        logger.warn("Turn off ray tracing in Video settings before using Vibrant Toggle.");
        return;
    }

    auto target = current == GraphicsMode::Advanced ? mPreviousVanillaMode : GraphicsMode::Advanced;
    logger.info("Request graphics mode: current={}, target={}",
                static_cast<int>(current), static_cast<int>(target));
    auto& graphicsModeOption = static_cast<IntOption&>(*options.get(OptionID::GraphicsMode));
    graphicsModeOption.set(static_cast<int>(target), true);
    auto actual = options.getGraphicsMode();
    if (actual != target) {
        logger.warn("Graphics-mode option did not apply: requested={}, actual={}",
                    static_cast<int>(target), static_cast<int>(actual));
        return;
    }
    if (current == GraphicsMode::Simple || current == GraphicsMode::Fancy) {
        mPreviousVanillaMode = current;
    }
    options.saveIfNeeded();
    logger.info("Vibrant Visuals {}.", target == GraphicsMode::Advanced ? "enabled" : "disabled");
}

} // namespace my_mod

LL_REGISTER_MOD(my_mod::MyMod, my_mod::MyMod::getInstance());
