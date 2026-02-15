#include <jni.h>
#include "NitroGrpcOnLoad.hpp"

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
  return margelo::nitro::nitrogrpc::initialize(vm);
}
