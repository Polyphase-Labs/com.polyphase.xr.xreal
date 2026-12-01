#if PLATFORM_ANDROID

#include "Tracking/XrealLink.h"

#include "Engine/Engine.h"
#include "System/SystemTypes.h"

#include <android/multinetwork.h>
#include <android/native_activity.h>
#include <jni.h>

#include <cstring>
#include <string>

// Finds the phone's network that the glasses are on and ties a socket to it.
//
// Android gives each network (Wi-Fi, mobile data, a USB adapter) its own routing table, and an
// ordinary socket only uses the default one, so it would never reach the glasses. The network
// is found by its address: the phone is given a 169.254.x.x address on the glasses' link.
// Needs the ACCESS_NETWORK_STATE and INTERNET permissions in the app's manifest.

namespace
{
    // Clears a pending Java exception. Returns true if there was one.
    bool HadException(JNIEnv* env)
    {
        if (env->ExceptionCheck())
        {
            env->ExceptionClear();
            return true;
        }
        return false;
    }

    // Returns the network's handle, or 0 if it has no address starting with hostPrefix.
    jlong HandleIfOnGlassesLink(JNIEnv* env, jobject connectivity, jmethodID getLinkProperties, jobject network, const char* hostPrefix)
    {
        jobject properties = env->CallObjectMethod(connectivity, getLinkProperties, network);
        if (HadException(env) || properties == nullptr)
        {
            return 0;
        }

        jclass propertiesClass = env->GetObjectClass(properties);
        jmethodID getLinkAddresses = env->GetMethodID(propertiesClass, "getLinkAddresses", "()Ljava/util/List;");
        jobject addresses = (getLinkAddresses != nullptr) ? env->CallObjectMethod(properties, getLinkAddresses) : nullptr;
        if (HadException(env) || addresses == nullptr)
        {
            return 0;
        }

        jclass listClass = env->GetObjectClass(addresses);
        jmethodID size = env->GetMethodID(listClass, "size", "()I");
        jmethodID get = env->GetMethodID(listClass, "get", "(I)Ljava/lang/Object;");
        if (HadException(env) || size == nullptr || get == nullptr)
        {
            return 0;
        }

        bool found = false;
        const jint count = env->CallIntMethod(addresses, size);
        for (jint i = 0; i < count && !found; ++i)
        {
            jobject linkAddress = env->CallObjectMethod(addresses, get, i);
            if (HadException(env) || linkAddress == nullptr)
            {
                continue;
            }
            jmethodID getAddress = env->GetMethodID(env->GetObjectClass(linkAddress), "getAddress", "()Ljava/net/InetAddress;");
            jobject inetAddress = (getAddress != nullptr) ? env->CallObjectMethod(linkAddress, getAddress) : nullptr;
            if (HadException(env) || inetAddress == nullptr)
            {
                continue;
            }
            jmethodID getHostAddress = env->GetMethodID(env->GetObjectClass(inetAddress), "getHostAddress", "()Ljava/lang/String;");
            jstring text = (getHostAddress != nullptr) ? static_cast<jstring>(env->CallObjectMethod(inetAddress, getHostAddress)) : nullptr;
            if (HadException(env) || text == nullptr)
            {
                continue;
            }
            const char* chars = env->GetStringUTFChars(text, nullptr);
            if (chars != nullptr)
            {
                found = strncmp(chars, hostPrefix, strlen(hostPrefix)) == 0;
                env->ReleaseStringUTFChars(text, chars);
            }
        }

        if (!found)
        {
            return 0;
        }

        jmethodID getNetworkHandle = env->GetMethodID(env->GetObjectClass(network), "getNetworkHandle", "()J");
        const jlong handle = (getNetworkHandle != nullptr) ? env->CallLongMethod(network, getNetworkHandle) : 0;
        return HadException(env) ? 0 : handle;
    }
}

namespace XrealAndroid
{
    bool BindSocketToGlasses(int socketFd, const char* hostPrefix, std::string& outReason)
    {
        SystemState& system = GetEngineState()->mSystem;
        if (system.mActivity == nullptr)
        {
            outReason = "The app is not ready yet";
            return false;
        }

        JavaVM* vm = system.mActivity->vm;
        JNIEnv* env = nullptr;
        bool attached = false;
        if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK)
        {
            if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK)
            {
                outReason = "Could not reach Android from the tracking thread";
                return false;
            }
            attached = true;
        }

        jlong handle = 0;
        bool permissionProblem = false;

        // Frees every Java reference made below in one go.
        if (env->PushLocalFrame(64) == 0)
        {
            jobject activity = system.mActivity->clazz;
            jmethodID getSystemService = env->GetMethodID(
                env->GetObjectClass(activity), "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;");
            jstring serviceName = env->NewStringUTF("connectivity");
            jobject connectivity = (getSystemService != nullptr)
                ? env->CallObjectMethod(activity, getSystemService, serviceName)
                : nullptr;

            if (!HadException(env) && connectivity != nullptr)
            {
                jclass connectivityClass = env->GetObjectClass(connectivity);
                jmethodID getAllNetworks = env->GetMethodID(connectivityClass, "getAllNetworks", "()[Landroid/net/Network;");
                jmethodID getLinkProperties = env->GetMethodID(
                    connectivityClass, "getLinkProperties", "(Landroid/net/Network;)Landroid/net/LinkProperties;");
                jobjectArray networks = (getAllNetworks != nullptr)
                    ? static_cast<jobjectArray>(env->CallObjectMethod(connectivity, getAllNetworks))
                    : nullptr;

                // A missing ACCESS_NETWORK_STATE permission shows up here as an exception.
                permissionProblem = HadException(env);

                if (!permissionProblem && networks != nullptr && getLinkProperties != nullptr)
                {
                    const jsize count = env->GetArrayLength(networks);
                    for (jsize i = 0; i < count && handle == 0; ++i)
                    {
                        jobject network = env->GetObjectArrayElement(networks, i);
                        if (network != nullptr)
                        {
                            handle = HandleIfOnGlassesLink(env, connectivity, getLinkProperties, network, hostPrefix);
                            env->DeleteLocalRef(network);
                        }
                    }
                }
            }
            env->PopLocalFrame(nullptr);
        }

        if (attached)
        {
            vm->DetachCurrentThread();
        }

        if (permissionProblem)
        {
            outReason = "The app may not list networks. It needs the ACCESS_NETWORK_STATE permission";
            return false;
        }
        if (handle == 0)
        {
            outReason = "Glasses not found. Plug them in over USB-C";
            return false;
        }
        if (android_setsocknetwork(static_cast<net_handle_t>(handle), socketFd) != 0)
        {
            outReason = "Android would not let the app use the glasses' network. It needs the INTERNET permission";
            return false;
        }
        return true;
    }
}

#endif
