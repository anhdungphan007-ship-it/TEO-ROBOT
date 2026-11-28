package vn.teorobot.phone;
import android.media.*;
import java.util.concurrent.*;
import java.util.function.*;
final class AudioEngine {
 private final ArrayBlockingQueue<byte[]> output=new ArrayBlockingQueue<>(60);
 private final Consumer<String> error;
 private volatile boolean closed=false,recording=false;
 private volatile AudioRecord recorder;
 private final AudioTrack player;
 private volatile long writtenSamples=0;private volatile int playbackEpoch=0;private volatile Runnable drained;
 private Thread capture;
 private final Thread playback;
 AudioEngine(int rate,Consumer<String> error){
  this.error=error;int min=AudioTrack.getMinBufferSize(rate,AudioFormat.CHANNEL_OUT_MONO,AudioFormat.ENCODING_PCM_16BIT);
  if(min<=0)throw new IllegalStateException("Loa không hỗ trợ sample rate máy chủ");
  player=new AudioTrack.Builder().setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_SPEECH).build()).setAudioFormat(new AudioFormat.Builder().setSampleRate(rate).setChannelMask(AudioFormat.CHANNEL_OUT_MONO).setEncoding(AudioFormat.ENCODING_PCM_16BIT).build()).setBufferSizeInBytes(Math.max(min,rate/2)).setTransferMode(AudioTrack.MODE_STREAM).build();
  if(player.getState()!=AudioTrack.STATE_INITIALIZED){player.release();throw new IllegalStateException("Không mở được loa");}
  player.play();playback=new Thread(()->{
   long decoder=0;try{decoder=Opus.decoder(rate);if(decoder==0)throw new IllegalStateException("Không tạo được decoder Opus");
    while(!closed){byte[] packet=output.poll(200,TimeUnit.MILLISECONDS);if(packet==null){Runnable done=drained;if(done!=null&&output.isEmpty()&&Integer.toUnsignedLong(player.getPlaybackHeadPosition())>=writtenSamples){drained=null;done.run();}continue;}int epoch=playbackEpoch;short[] pcm=Opus.decode(decoder,packet);if(pcm==null)throw new IllegalStateException("Gói Opus không hợp lệ");int p=0;while(!closed&&epoch==playbackEpoch&&p<pcm.length){int n=player.write(pcm,p,pcm.length-p,AudioTrack.WRITE_BLOCKING);if(n<=0)throw new IllegalStateException("Lỗi phát âm thanh");p+=n;if(epoch==playbackEpoch)writtenSamples+=n;}}
   }catch(InterruptedException ignored){}catch(Throwable e){if(!closed)error.accept("Lỗi giải mã/phát audio");}finally{if(decoder!=0)Opus.freeDecoder(decoder);try{player.stop();}catch(Exception ignored){}player.release();}
  },"teo-speaker");playback.start();
 }
 void enqueue(byte[] packet){if(!closed&&!output.offer(packet))error.accept("Âm thanh đến quá nhanh; đã ngắt để tránh tích hàng đợi");}
 void afterPlayback(Runnable action){drained=action;}
 synchronized void startRecording(Consumer<byte[]> send){startRecording(send,null);}
 synchronized void startRecording(Consumer<byte[]> send,Runnable speechEnd){
  if(closed||recording||capture!=null&&capture.isAlive())throw new IllegalStateException("Mic đang dừng; thử lại sau");
  recording=true;capture=new Thread(()->{long encoder=0;AudioRecord r=null;try{
   int min=AudioRecord.getMinBufferSize(16000,AudioFormat.CHANNEL_IN_MONO,AudioFormat.ENCODING_PCM_16BIT);
   if(min<=0)throw new IllegalStateException();
   r=new AudioRecord(MediaRecorder.AudioSource.VOICE_RECOGNITION,16000,AudioFormat.CHANNEL_IN_MONO,AudioFormat.ENCODING_PCM_16BIT,Math.max(min,7680));recorder=r;
   if(r.getState()!=AudioRecord.STATE_INITIALIZED)throw new IllegalStateException();
   encoder=Opus.encoder();if(encoder==0)throw new IllegalStateException();if(!recording||closed)return;r.startRecording();short[] frame=new short[960];int used=0;VoiceGate vad=new VoiceGate();
   while(recording&&!closed){int n=r.read(frame,used,960-used,AudioRecord.READ_BLOCKING);if(n<=0){if(!recording||closed)break;throw new IllegalStateException();}used+=n;if(used==960){byte[] packet=Opus.encode(encoder,frame);if(packet==null)throw new IllegalStateException();if(recording&&!closed)send.accept(packet);if(speechEnd!=null&&vad.accept(frame))speechEnd.run();used=0;}}
  }catch(Throwable e){if(recording&&!closed)error.accept("Không thu/mã hóa được mic. Kiểm tra quyền và ứng dụng khác đang dùng mic.");}finally{recording=false;recorder=null;if(r!=null){try{r.stop();}catch(Exception ignored){}r.release();}if(encoder!=0)Opus.freeEncoder(encoder);}},"teo-microphone");capture.start();
 }
 void stopRecording(){recording=false;AudioRecord r=recorder;if(r!=null)try{r.stop();}catch(Exception ignored){}}
 void silence(){playbackEpoch++;drained=null;output.clear();writtenSamples=0;try{player.pause();player.flush();if(!closed)player.play();}catch(Exception ignored){}}
 void close(){closed=true;stopRecording();output.clear();try{player.pause();player.flush();}catch(Exception ignored){}playback.interrupt();}
}
