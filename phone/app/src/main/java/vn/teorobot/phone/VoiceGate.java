package vn.teorobot.phone;
/** Simple frame-energy VAD; 60 ms frames, no wake-word or background recording. */
final class VoiceGate {
 private double noise=100; private int voiced=0,quiet=0,frames=0; private boolean speech=false,ended=false;
 boolean accept(short[] samples){
  if(ended)return false;frames++;double sum=0;for(short x:samples)sum+=(double)x*x;
  double rms=Math.sqrt(sum/Math.max(1,samples.length));boolean voice=rms>Math.max(350,noise*3);
  if(!speech&&!voice)noise=Math.min(1500,noise*.95+rms*.05);
  if(voice){voiced++;quiet=0;if(voiced>=3)speech=true;}else{voiced=0;quiet++;}
  if(speech&&quiet>=12){ended=true;return true;}return false;
 }
 boolean heardSpeech(){return speech;}
}
