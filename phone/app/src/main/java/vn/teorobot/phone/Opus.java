package vn.teorobot.phone;
final class Opus {
 static { System.loadLibrary("teo_opus"); }
 static native long encoder(); static native long decoder(int rate);
 static native byte[] encode(long h,short[] pcm);static native short[] decode(long h,byte[] packet);
 static native void freeEncoder(long h);static native void freeDecoder(long h);
}
