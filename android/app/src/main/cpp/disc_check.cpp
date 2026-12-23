#include "disc_image.h"

#include <exception>
#include <jni.h>

// Use the same image reader and retail executable check as the game. A bad
// replacement must never remove a player's working copy.
extern "C" JNIEXPORT jboolean JNICALL
Java_org_ghclassic_android_DiscImporter_matchesBuild(JNIEnv *env, jobject, jstring path)
{
    const char *file = env->GetStringUTFChars(path, nullptr);
    if (!file)
        return JNI_FALSE;
    bool valid = false;
    try
    {
        valid = gh2::android::matchesBuild(file);
    }
    catch (const std::exception &)
    {
        // Never unwind C++ exceptions across the JNI boundary.
    }
    env->ReleaseStringUTFChars(path, file);
    return valid ? JNI_TRUE : JNI_FALSE;
}
