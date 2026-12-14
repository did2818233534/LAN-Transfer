#include "application/engine.hpp"
#include <jni.h>
// The same Kotlin HandlerThread owns all calls, including destruction.
static S readBytes(JNIEnv *env, jbyteArray a) {
    S s(env->GetArrayLength(a), '\0');
    env->GetByteArrayRegion(a, 0, s.size(), (jbyte *)s.data());
    return s;
}
static jbyteArray array(JNIEnv *env, const S &s) {
    auto a = env->NewByteArray(s.size());
    if (a)
        env->SetByteArrayRegion(a, 0, s.size(), (const jbyte *)s.data());
    return a;
}
struct Instance {
    jobject owner;
    std::unique_ptr<Engine> engine;
};
extern "C" JNIEXPORT jlong JNICALL Java_dev_near_Native_create(JNIEnv *env, jobject obj, jbyteArray root) {
    auto p = std::make_unique<Instance>();
    auto method = env->GetMethodID(env->GetObjectClass(obj), "openSource", "([BJ)I");
    if (!method)
        return 0;
    p->owner = env->NewGlobalRef(obj);
    try {
        p->engine = std::make_unique<Engine>(
            readBytes(env, root), [env, owner = p->owner, method](S uri, int64_t size) {
                auto arg = array(env, uri);
                auto fd = env->CallIntMethod(owner, method, arg, jlong(size));
                env->DeleteLocalRef(arg);
                if (env->ExceptionCheck()) {
                    env->ExceptionClear();
                    return -1;
                }
                return int(fd);
            });
        return reinterpret_cast<jlong>(p.release());
    } catch (...) {
        env->DeleteGlobalRef(p->owner);
        return 0;
    }
}
extern "C" JNIEXPORT jbyteArray JNICALL Java_dev_near_Native_step(JNIEnv *env, jobject, jlong handle,
                                                                  jbyteArray input) {
    try {
        auto p = reinterpret_cast<Instance *>(handle);
        auto state = p->engine->call(input ? J::parse(readBytes(env, input)) : J());
        if (state.is_null())
            return nullptr;
        return array(env, state.dump(-1, ' ', false, J::error_handler_t::replace));
    } catch (...) {
        return array(env, R"({"status":"操作失败，请检查本地存储","rows":[]})");
    }
}
extern "C" JNIEXPORT void JNICALL Java_dev_near_Native_destroy(JNIEnv *env, jobject, jlong handle) {
    auto p = reinterpret_cast<Instance *>(handle);
    env->DeleteGlobalRef(p->owner);
    delete p;
}
