#include <aidl/android/hardware/graphics/composer3/DisplayAttribute.h>
#include <aidl/android/hardware/graphics/composer3/IComposer.h>
#include <aidl/android/hardware/graphics/composer3/IComposerClient.h>
#include <android/binder_manager.h>

#include <cstdint>
#include <iostream>
#include <memory>
#include <vector>

using aidl::android::hardware::graphics::composer3::DisplayAttribute;
using aidl::android::hardware::graphics::composer3::IComposer;
using aidl::android::hardware::graphics::composer3::IComposerClient;

int main() {
    auto binder = ndk::SpAIBinder(AServiceManager_checkService(
        "android.hardware.graphics.composer3.IComposer/default"));
    if (!binder.get()) {
        std::cerr << "HWC3 composer service unavailable\n";
        return 2;
    }
    auto composer = IComposer::fromBinder(binder);
    if (!composer) {
        std::cerr << "Could not create IComposer proxy\n";
        return 2;
    }
    std::shared_ptr<IComposerClient> client;
    auto status = composer->createClient(&client);
    if (!status.isOk() || !client) {
        std::cerr << "createClient failed: " << status.getDescription() << '\n';
        return 3;
    }

    // Google Pixel Fold's stable physical display addresses from vendor display config.
    constexpr int64_t displays[] = {4619827677550801152LL, 4619827677550801153LL};
    for (const auto display : displays) {
        std::vector<int32_t> configs;
        status = client->getDisplayConfigs(display, &configs);
        std::cout << "display " << display << ": "
                  << (status.isOk() ? "configs" : status.getDescription()) << '\n';
        if (!status.isOk()) continue;
        int32_t active = -1;
        auto activeStatus = client->getActiveConfig(display, &active);
        std::cout << "  active=" << (activeStatus.isOk() ? std::to_string(active)
                                                          : activeStatus.getDescription()) << '\n';
        for (const int32_t config : configs) {
            int32_t width = 0, height = 0, period = 0;
            auto sw = client->getDisplayAttribute(display, config, DisplayAttribute::WIDTH, &width);
            auto sh = client->getDisplayAttribute(display, config, DisplayAttribute::HEIGHT, &height);
            auto sp = client->getDisplayAttribute(display, config, DisplayAttribute::VSYNC_PERIOD, &period);
            std::cout << "  config=" << config << " size="
                      << (sw.isOk() ? std::to_string(width) : "?") << 'x'
                      << (sh.isOk() ? std::to_string(height) : "?") << " period_ns="
                      << (sp.isOk() ? std::to_string(period) : "?");
            if (sp.isOk() && period > 0) std::cout << " rate_hz=" << 1e9 / period;
            std::cout << '\n';
        }
    }
    return 0;
}
