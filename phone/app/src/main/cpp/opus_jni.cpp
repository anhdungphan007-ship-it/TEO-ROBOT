#include <jni.h>
#include <opus.h>
#include <cstdint>
#include <vector>
extern "C" JNIEXPORT jlong JNICALL Java_vn_teorobot_phone_Opus_encoder(JNIEnv*,jclass){int e;auto* p=opus_encoder_create(16000,1,OPUS_APPLICATION_VOIP,&e);if(e!=OPUS_OK)return 0;opus_encoder_ctl(p,OPUS_SET_BITRATE(24000));opus_encoder_ctl(p,OPUS_SET_COMPLEXITY(5));return reinterpret_cast<jlong>(p);}
extern "C" JNIEXPORT jlong JNICALL Java_vn_teorobot_phone_Opus_decoder(JNIEnv*,jclass,jint rate){int e;auto* p=opus_decoder_create(rate,1,&e);return e==OPUS_OK?reinterpret_cast<jlong>(p):0;}
extern "C" JNIEXPORT jbyteArray JNICALL Java_vn_teorobot_phone_Opus_encode(JNIEnv* env,jclass,jlong h,jshortArray in){if(!h||env->GetArrayLength(in)!=960)return nullptr;opus_int16 pcm[960];env->GetShortArrayRegion(in,0,960,pcm);unsigned char packet[1500];int n=opus_encode(reinterpret_cast<OpusEncoder*>(h),pcm,960,packet,sizeof(packet));if(n<=0)return nullptr;auto out=env->NewByteArray(n);env->SetByteArrayRegion(out,0,n,reinterpret_cast<jbyte*>(packet));return out;}
extern "C" JNIEXPORT jshortArray JNICALL Java_vn_teorobot_phone_Opus_decode(JNIEnv* env,jclass,jlong h,jbyteArray in){int n=env->GetArrayLength(in);if(!h||n<1||n>4096)return nullptr;std::vector<unsigned char> packet(n);env->GetByteArrayRegion(in,0,n,reinterpret_cast<jbyte*>(packet.data()));opus_int16 pcm[5760];int count=opus_decode(reinterpret_cast<OpusDecoder*>(h),packet.data(),n,pcm,5760,0);if(count<0)return nullptr;auto out=env->NewShortArray(count);env->SetShortArrayRegion(out,0,count,pcm);return out;}
extern "C" JNIEXPORT void JNICALL Java_vn_teorobot_phone_Opus_freeEncoder(JNIEnv*,jclass,jlong h){if(h)opus_encoder_destroy(reinterpret_cast<OpusEncoder*>(h));}
extern "C" JNIEXPORT void JNICALL Java_vn_teorobot_phone_Opus_freeDecoder(JNIEnv*,jclass,jlong h){if(h)opus_decoder_destroy(reinterpret_cast<OpusDecoder*>(h));}
