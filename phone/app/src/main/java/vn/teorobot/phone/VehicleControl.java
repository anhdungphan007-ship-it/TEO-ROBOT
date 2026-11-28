package vn.teorobot.phone;

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.os.*;
import android.speech.*;
import android.speech.tts.TextToSpeech;
import android.text.InputType;
import android.widget.*;
import okhttp3.*;
import org.json.*;
import java.net.URI;
import java.text.Normalizer;
import java.util.*;
import java.util.concurrent.TimeUnit;
import java.util.function.Consumer;

/** Foreground, explicitly initiated control. Never arms hardware or changes GPIO. */
final class VehicleControl implements RecognitionListener {
 private final Activity activity;
 private final Consumer<String> report;
 private final Runnable beforeListen;
 private final Handler ui = new Handler(Looper.getMainLooper());
 private final OkHttpClient http = new OkHttpClient.Builder().connectTimeout(2,TimeUnit.SECONDS)
  .readTimeout(2,TimeUnit.SECONDS).callTimeout(3,TimeUnit.SECONDS)
  .followRedirects(false).followSslRedirects(false).build();
 private final String session = UUID.randomUUID().toString();
 private int sequence=0, generation=0;
 private boolean foreground=true, closed=false, busy=false, ttsReady=false;
 private SpeechRecognizer recognizer;
 private TextToSpeech tts;
 private final EditText address, token;

 VehicleControl(Activity a, LinearLayout layout, JSONObject settings, Consumer<String> report, Runnable beforeListen) {
  activity=a;this.report=report;this.beforeListen=beforeListen;
  TextView info=new TextView(a);info.setTextColor(0xffc9e6f5);
  info.setText("4. Điều khiển xe bằng mic điện thoại\nBấm Nói lệnh xe rồi nói: tiến, lùi, trái, phải, dừng, bật đèn, tắt đèn. Mỗi lệnh di chuyển là một xung 200 ms. Cần firmware xe v0.3.0 và mở khóa thủ công trên Dashboard. Chưa có gọi Tèo ơi liên tục. Nhận giọng nói tùy dịch vụ Android, có thể cần Internet.");layout.addView(info);
  address=field(layout,"IP LAN của ESP32, ví dụ http://192.168.1.20",settings.optString("vehicle_url",""),false);
  token=field(layout,"Token Dashboard ESP32 (riêng với token AI)",settings.optString("vehicle_token",""),true);
  button(layout,"Nói lệnh xe",this::listen);
  for(String command:new String[]{"Tiến","Lùi","Trái","Phải","Bật đèn","Tắt đèn","Dừng"})
   button(layout,command,()->send(command));
  tts=new TextToSpeech(a,status->{ttsReady=status==TextToSpeech.SUCCESS;if(ttsReady)ttsReady=tts.setLanguage(new Locale("vi","VN"))>=0;});
 }
 private EditText field(LinearLayout l,String hint,String value,boolean secret){EditText e=new EditText(activity);e.setTextColor(0xffffffff);e.setHintTextColor(0xffa0b4c5);e.setHint(hint);e.setSingleLine(true);e.setInputType(secret?InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_PASSWORD:InputType.TYPE_CLASS_TEXT);e.setText(value);l.addView(e);return e;}
 private void button(LinearLayout l,String label,Runnable action){Button b=new Button(activity);b.setText(label);b.setAllCaps(false);b.setOnClickListener(v->{try{action.run();}catch(Exception e){report.accept(e.getMessage());}});l.addView(b);}
 void save(JSONObject settings)throws JSONException {settings.put("vehicle_url",address.getText().toString().trim()).put("vehicle_token",token.getText().toString().trim());}
 static String endpoint(String value){
  try {
   URI u=new URI(value.trim());String host=u.getHost();
   if(!"http".equals(u.getScheme())||host==null||u.getUserInfo()!=null||u.getQuery()!=null||u.getFragment()!=null||!(u.getPath().isEmpty()||"/".equals(u.getPath()))||u.getPort()>65535)throw new Exception();
   String[] p=host.split("\\.");if(p.length!=4)throw new Exception();int[] n=new int[4];
   for(int i=0;i<4;i++){if(!p[i].matches("0|[1-9][0-9]{0,2}"))throw new Exception();n[i]=Integer.parseInt(p[i]);if(n[i]>255)throw new Exception();}
   if(!(n[0]==10||(n[0]==172&&n[1]>=16&&n[1]<=31)||(n[0]==192&&n[1]==168)))throw new Exception();
   return "http://"+u.getRawAuthority()+"/api/vehicle";
  }catch(Exception e){throw new IllegalArgumentException("Nhập IP Wi-Fi nội bộ của ESP32: http://192.168.x.x (không thêm đường dẫn)");}
 }
 static String parse(String value){
  String s=Normalizer.normalize(value.toLowerCase(Locale.ROOT),Normalizer.Form.NFD).replaceAll("\\p{M}","").replace('đ','d').replaceAll("[^a-z0-9 ]"," ").trim().replaceAll(" +"," ");
  if(s.startsWith("teo oi "))s=s.substring(7);else if(s.startsWith("teo "))s=s.substring(4);
  switch(s){case "tien":case "tien len":return "forward";case "lui":case "lui lai":return "backward";case "trai":case "quay trai":return "left";case "phai":case "quay phai":return "right";case "dung":case "dung lai":case "dung xe":return "stop";case "bat den":return "on";case "tat den":return "off";default:return null;}
 }
 void listen(){
  if(busy){report.accept("Đang chờ ESP32; có thể bấm Dừng ngay");return;}
  beforeListen.run();if(tts!=null)tts.stop();
  if(activity.checkSelfPermission(Manifest.permission.RECORD_AUDIO)!=PackageManager.PERMISSION_GRANTED){activity.requestPermissions(new String[]{Manifest.permission.RECORD_AUDIO},8);report.accept("Cấp quyền mic rồi bấm Nói lệnh xe lần nữa");return;}
  if(!SpeechRecognizer.isRecognitionAvailable(activity)){report.accept("Chưa có dịch vụ nhận giọng nói trên điện thoại; dùng nút điều khiển");return;}
  cancelRecognition();recognizer=SpeechRecognizer.createSpeechRecognizer(activity);recognizer.setRecognitionListener(this);
  Intent i=new Intent(RecognizerIntent.ACTION_RECOGNIZE_SPEECH);i.putExtra(RecognizerIntent.EXTRA_LANGUAGE_MODEL,RecognizerIntent.LANGUAGE_MODEL_FREE_FORM);i.putExtra(RecognizerIntent.EXTRA_LANGUAGE,"vi-VN");i.putExtra(RecognizerIntent.EXTRA_MAX_RESULTS,1);
  recognizer.startListening(i);report.accept("Đang nghe lệnh xe bằng mic điện thoại…");
 }
 private void cancelRecognition(){if(recognizer!=null){recognizer.cancel();recognizer.destroy();recognizer=null;}}
 void send(String phrase){
  if(!foreground||closed)return;
  String command=parse(phrase);if(command==null){report.accept("Chưa gửi lệnh: chỉ nhận tiến, lùi, trái, phải, dừng, bật đèn, tắt đèn");return;}
  pauseSpeech();
  boolean stop="stop".equals(command);
  if(busy&&!stop){report.accept("Đang chờ ESP32; có thể bấm Dừng ngay");return;}
  try{
   String url=endpoint(address.getText().toString());String key=token.getText().toString().trim();if(key.isEmpty())throw new IllegalArgumentException("Nhập token Dashboard ESP32");
   if(stop){generation++;http.dispatcher().cancelAll();cancelRecognition();}
   final int g=generation;busy=true;
   JSONObject data=new JSONObject().put("session",session).put("sequence",++sequence);
   if(stop)data.put("action","stop");
   else if("on".equals(command)||"off".equals(command))data.put("action","light").put("enabled","on".equals(command)).put("brightness",30).put("group",0).put("blink",false);
   else data.put("action","drive").put("rear","forward".equals(command)?1:"backward".equals(command)?-1:0).put("front","left".equals(command)?-1:"right".equals(command)?1:0).put("duration_ms",200);
   Request request=new Request.Builder().url(url).header("X-TEO-Token",key).post(RequestBody.create(data.toString(),MediaType.get("application/json"))).build();
   report.accept("Đang gửi lệnh: "+phrase);
   http.newCall(request).enqueue(new Callback(){
    public void onFailure(Call call,java.io.IOException e){complete(g,"Không nhận được xác nhận ESP32. Kiểm tra Wi-Fi, IP và firmware xe.",false);}
    public void onResponse(Call call,Response r){try(Response response=r){if(!response.isSuccessful()||response.body()==null)throw new Exception();okio.BufferedSource source=response.body().source();source.request(8193);if(source.buffer().size()>8192)throw new Exception();JSONObject result=new JSONObject(source.buffer().readUtf8());boolean ok=result.optBoolean("ok",false);complete(g,(ok?"ESP32: ":"Từ chối: ")+result.optString("message","Không có xác nhận"),ok);}catch(Exception e){complete(g,"ESP32 không trả lời đúng giao thức xe v0.3.0; chưa xác nhận lệnh",false);}}
   });
  }catch(Exception e){busy=false;report.accept(e.getMessage());}
 }
 private void complete(int g,String message,boolean ok){ui.post(()->{if(g!=generation||!foreground||closed)return;busy=false;report.accept(message);if(ttsReady)tts.speak(ok?"Dạ, ESP32 đã nhận lệnh": "Không thực hiện được lệnh. Kiểm tra màn hình",TextToSpeech.QUEUE_FLUSH,null,"vehicle");});}
 void pauseSpeech(){cancelRecognition();if(tts!=null)tts.stop();}
 void resume(){foreground=true;}
 void suspend(){if(!foreground)return;send("Dừng");foreground=false;generation++;busy=false;cancelRecognition();if(tts!=null)tts.stop();}
 void close(){suspend();closed=true;cancelRecognition();if(tts!=null)tts.shutdown();http.dispatcher().cancelAll();http.connectionPool().evictAll();}
 @Override public void onResults(Bundle b){ArrayList<String> values=b.getStringArrayList(SpeechRecognizer.RESULTS_RECOGNITION);cancelRecognition();if(foreground&&values!=null&&!values.isEmpty())send(values.get(0));}
 @Override public void onError(int e){cancelRecognition();if(foreground)report.accept("Không nhận được giọng nói ("+e+"). Bấm Nói lệnh xe để thử lại.");}
 @Override public void onReadyForSpeech(Bundle b){} @Override public void onBeginningOfSpeech(){} @Override public void onRmsChanged(float f){} @Override public void onBufferReceived(byte[] b){} @Override public void onEndOfSpeech(){} @Override public void onPartialResults(Bundle b){} @Override public void onEvent(int e,Bundle b){}
}
