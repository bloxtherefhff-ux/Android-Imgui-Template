
#include <jni.h>
#include <android/log.h>
#include <cstring>

#include "Zygisk.hpp"

#define LOG_TAG "AmongUsZygisk"

#define LOGI(...) \
    __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

#define LOGE(...) \
    __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

class AmongUsZygiskProbe final : public zygisk::ModuleBase {
public:

    void onLoad(zygisk::Api* api, JNIEnv* env) override {
        api_ = api;
        env_ = env;

        if (api_) {
            LOGI("SUCCESS: Zygisk API onLoad called");

            unsigned int flags =
                static_cast<unsigned int>(api_->getFlags());

            LOGI("API flags: 0x%08x", flags);
        } else {
            LOGE("ERROR: Zygisk API handle is null");
        }

        if (!env_) {
            LOGE("ERROR: JNI environment is null");
        }
    }

    void preAppSpecialize(
        zygisk::AppSpecializeArgs* args
    ) override {

        if (!env_ || !args) {
            LOGE("ERROR: Missing JNI environment or arguments");
            return;
        }

        jstring processName = args->nice_name;

        if (!processName) {
            LOGE("ERROR: Process name is null");
            return;
        }

        const char* name =
            env_->GetStringUTFChars(processName, nullptr);

        if (!name) {
            LOGE("ERROR: Cannot read process name");
            return;
        }

        target_ =
            std::strcmp(name, "com.innersloth.spacemafia") == 0;

        LOGI(
            "preAppSpecialize: %s | Target: %s",
            name,
            target_ ? "YES" : "NO"
        );

        env_->ReleaseStringUTFChars(processName, name);
    }

    void postAppSpecialize(
        const zygisk::AppSpecializeArgs* args
    ) override {

        if (target_) {
            LOGI("SUCCESS: Among Us postAppSpecialize reached");
        }
    }

private:
    zygisk::Api* api_ = nullptr;
    JNIEnv* env_ = nullptr;
    bool target_ = false;
};

REGISTER_ZYGISK_MODULE(AmongUsZygiskProbe)
