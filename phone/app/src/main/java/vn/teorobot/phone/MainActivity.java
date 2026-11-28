package vn.teorobot.phone;
import android.Manifest;import android.app.*;import android.os.*;import android.content.*;import android.content.pm.PackageManager;import android.graphics.Color;import android.net.Uri;import android.text.InputType;import android.view.*;import android.widget.*;import android.speech.*;import android.speech.tts.TextToSpeech;
import org.json.*;import java.util.*;

public class MainActivity extends Activity implements Client.Events,RobotLink.Events {
 private Client client;private Vault vault;private JSONObject settings;private RobotLink robot;private UpdaterPanel updater;
 private TextView state,history,activation,robotState,result;private EditText ota,ws,token,text,address,robotToken;
 private Button talk;private Switch continuous;private String device,clientId;private boolean connected=false,foreground=true;
 private LinearLayout current;private final List<ScrollView> pages=new ArrayList<>();private LinearLayout pageHost;
 private final Handler health=new Handler(Looper.getMainLooper());
 private final Runnable poll=new Runnable(){public void run(){if(foreground&&robot!=null&&robot.configured()&&!robot.isUpdating())robot.check(r->{if(!r.optBoolean("ok"))robotState.setText("ESP32: "+r.optString("message"));});health.postDelayed(this,2500);}};
 private SpeechRecognizer recognizer;private TextToSpeech tts;private boolean ttsReady=false;private int recognitionEpoch=0;
 private int pad(int n){return (int)(n*getResources().getDisplayMetrics().density);}
 private TextView output(String s,int size){TextView t=new TextView(this);t.setText(s);t.setTextSize(size);t.setTextColor(0xffc9e6f5);t.setPadding(0,pad(8),0,pad(8));t.setTextIsSelectable(true);current.addView(t);return t;}
 private EditText field(String hint,String value,boolean secret){EditText e=new EditText(this);e.setTextColor(Color.WHITE);e.setHintTextColor(0xffa0b4c5);e.setHint(hint);e.setText(value);e.setSingleLine(true);e.setInputType(secret?InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_PASSWORD:InputType.TYPE_CLASS_TEXT);current.addView(e);return e;}
 private Button button(String label,Runnable action){Button b=new Button(this);b.setText(label);b.setAllCaps(false);current.addView(b,new LinearLayout.LayoutParams(-1,-2));b.setOnClickListener(v->{try{action.run();}catch(Exception e){status(e.getMessage());}});return b;}
 private void page(String title,LinearLayout tabs){ScrollView scroll=new ScrollView(this);LinearLayout p=new LinearLayout(this);p.setOrientation(1);p.setPadding(pad(14),0,pad(14),pad(20));scroll.addView(p);scroll.setVisibility(pages.isEmpty()?View.VISIBLE:View.GONE);pages.add(scroll);pageHost.addView(scroll,new LinearLayout.LayoutParams(-1,-1));current=p;Button tab=new Button(this);tab.setText(title);tab.setAllCaps(false);tabs.addView(tab);tab.setOnClickListener(v->{for(ScrollView x:pages)x.setVisibility(x==scroll?View.VISIBLE:View.GONE);});}
 @Override public void onCreate(Bundle saved){super.onCreate(saved);vault=new Vault(this);try{settings=new JSONObject(vault.load());}catch(Exception e){settings=new JSONObject();}
  clientId=settings.optString("client_id",UUID.randomUUID().toString());device=settings.optString("device","");if(device.isEmpty()){byte[] bytes=new byte[5];new java.security.SecureRandom().nextBytes(bytes);StringBuilder s=new StringBuilder("02");for(byte b:bytes)s.append(String.format(Locale.US,":%02x",b&255));device=s.toString();}
  LinearLayout root=new LinearLayout(this);root.setOrientation(1);root.setBackgroundColor(0xff102337);root.setPadding(0,pad(12),0,pad(8));setContentView(root);current=root;
  root.setOnApplyWindowInsetsListener((v,i)->{v.setPadding(0,i.getSystemWindowInsetTop(),0,i.getSystemWindowInsetBottom());return i;});
  state=output("TÈO · 0.3.1 — chưa kết nối",16);
  button("DỪNG KHẨN CẤP",()->{cancelRecognition();if(client!=null)client.interrupt();robot.stop(r->status(r.optString("message")));}).setBackgroundColor(0xffb52d46);
  HorizontalScrollView nav=new HorizontalScrollView(this);LinearLayout tabs=new LinearLayout(this);nav.addView(tabs);root.addView(nav);
  pageHost=new LinearLayout(this);pageHost.setOrientation(1);root.addView(pageHost,new LinearLayout.LayoutParams(-1,0,1));
  robot=new RobotLink(this);client=new Client(this,robot);
  page("AI Tiểu Trí",tabs);output("Trò chuyện và điều khiển robot trong cùng phiên",20);
  continuous=new Switch(this);continuous.setText("Hội thoại liên tục khi app ở phía trước");continuous.setTextColor(Color.WHITE);continuous.setChecked(settings.optBoolean("continuous",false));current.addView(continuous);continuous.setOnCheckedChangeListener((b,checked)->client.continuous(checked));client.continuous(continuous.isChecked());
  output("Bấm Nói một lần để bắt đầu. VAD gửi khi ngừng nói, đợi loa phát xong rồi nghe lượt tiếp theo nếu bật hội thoại liên tục. Chưa có wake word offline hoặc nghe khi khóa màn hình.",14);
  talk=button("Nói",()->{save();cancelRecognition();if(tts!=null)tts.stop();if(client.listening()){client.stop();return;}if(!connected){status("Kết nối Tiểu Trí trong Cài đặt trước");return;}if(checkSelfPermission(Manifest.permission.RECORD_AUDIO)!=PackageManager.PERMISSION_GRANTED){requestPermissions(new String[]{Manifest.permission.RECORD_AUDIO},7);return;}client.start();});
  button("Dừng hội thoại / mic / loa",()->{client.interrupt();robot.stop(r->{});cancelRecognition();if(tts!=null)tts.stop();});
  text=field("Nhập tin nhắn hoặc yêu cầu robot","",false);button("Gửi",()->{save();client.text(text.getText().toString());});
  history=output("Lịch sử chỉ giữ trên màn hình, không lưu vào bộ nhớ.",16);button("Xóa hội thoại trên màn hình",()->history.setText(""));
  page("Điều khiển xe",tabs);output("Nhấn giữ để chạy — thả để dừng",20);
  result=output("Chưa gửi lệnh. Mặc định sau boot motor bị khóa.",15);
  for(String[] item:new String[][]{{"TIẾN","forward"},{"LÙI","backward"},{"TRÁI","left"},{"PHẢI","right"}}){Button b=button(item[0],()->{});b.setMinHeight(pad(64));b.setOnTouchListener((v,event)->{try{if(event.getActionMasked()==MotionEvent.ACTION_DOWN){save();v.getParent().requestDisallowInterceptTouchEvent(true);robot.move(item[1],3000,false,this::showResult);return true;}if(event.getActionMasked()==MotionEvent.ACTION_UP||event.getActionMasked()==MotionEvent.ACTION_CANCEL){robot.release();v.getParent().requestDisallowInterceptTouchEvent(false);v.performClick();result.setText("Đã thả nút; motor dừng theo lệnh thả/giới hạn firmware");return true;}}catch(Exception e){status(e.getMessage());robot.release();}return true;});}
  output("Mỗi lần giữ tối đa 3 giây. Motor trước vẫn giới hạn 200 ms; không tự lặp xung.",14);
  button("Nói lệnh xe riêng",this::listenVehicle);button("Bật đèn",()->{save();robot.light(true,false,this::showResult);});button("Tắt đèn",()->{save();robot.light(false,false,this::showResult);});
  SeekBar speed=new SeekBar(this);speed.setMax(40);speed.setProgress(20);current.addView(speed);TextView speedText=output("Tốc độ mục tiêu 30%",15);speed.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){public void onProgressChanged(SeekBar s,int p,boolean user){speedText.setText("Tốc độ mục tiêu "+(p+10)+"%");}public void onStartTrackingTouch(SeekBar s){}public void onStopTrackingTouch(SeekBar s){}});
  button("Lưu tốc độ motor sau (khóa lại motor)",()->{save();robot.speed(speed.getProgress()+10,this::showResult);});
  button("Mở Dashboard để mở khóa thủ công",this::dashboard);
  page("Trạng thái robot",tabs);robotState=output("Chưa đọc ESP32",16);button("Kiểm tra kết nối",()->{save();robot.check(this::showResult);});button("Kiểm tra trạng thái motor",()->{save();robot.status(this::showResult);});
  page("Cài đặt kết nối",tabs);output("ESP32 — token Dashboard",20);
  address=field("IP ESP32 có hoặc không có http://",settings.optString("vehicle_url","http://192.168.4.1"),false);robotToken=field("Token Dashboard ESP32",settings.optString("vehicle_token",""),true);
  button("Lưu và kiểm tra ESP32",()->{save();robot.check(this::showResult);});button("Mở Dashboard",this::dashboard);
  output("Tiểu Trí — giữ nguyên tài khoản/Device ID",20);ota=field("OTA máy chủ Tiểu Trí (HTTPS)",settings.optString("ota","https://api.tenclass.net/xiaozhi/ota/"),false);ws=field("WebSocket Tiểu Trí (WSS)",settings.optString("ws",""),false);token=field("Token Tiểu Trí, khác token Dashboard",settings.optString("token",""),true);
  activation=output("Device ID: "+device,13);button("Lấy cấu hình / mã ghép",()->{save();client.discover(ota.getText().toString().trim(),device,clientId,(url,key)->{ws.setText(url);token.setText(key);save();});});button("Kết nối Tiểu Trí",()->{save();client.connect(ws.getText().toString().trim(),token.getText().toString().trim(),device,clientId);});button("Ngắt Tiểu Trí",()->client.disconnect());button("Lưu cấu hình",this::save);
  page("Cập nhật firmware",tabs);updater=new UpdaterPanel(this,current,robot,()->{cancelRecognition();client.disconnect();if(tts!=null)tts.stop();});
  tts=new TextToSpeech(this,code->{ttsReady=code==TextToSpeech.SUCCESS;if(ttsReady)ttsReady=tts.setLanguage(new Locale("vi","VN"))>=0;});
  try{save();}catch(Exception e){status(e.getMessage());}health.postDelayed(poll,2500);
 }
 private void save(){try{String o=ota.getText().toString().trim(),w=ws.getText().toString().trim();if(!o.isEmpty())Protocol.secureUrl(o,"https");if(!w.isEmpty())Protocol.secureUrl(w,"wss");robot.configure(address.getText().toString(),robotToken.getText().toString());settings.put("ota",o).put("ws",w).put("token",token.getText().toString().trim()).put("device",device).put("client_id",clientId).put("vehicle_url",robot.address()).put("vehicle_token",robotToken.getText().toString().trim()).put("dashboard",robot.address()).put("continuous",continuous.isChecked());vault.save(settings.toString());}catch(Exception e){throw new IllegalArgumentException("Không lưu được cấu hình: "+e.getMessage());}}
 private void dashboard(){save();cancelRecognition();client.interrupt();startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse(robot.address())));}
 private void showResult(JSONObject r){String message=r.optString("message");result.setText(message);status(message);}
 private void cancelRecognition(){recognitionEpoch++;if(recognizer!=null){recognizer.cancel();recognizer.destroy();recognizer=null;}}
 private void listenVehicle(){save();client.interrupt();cancelRecognition();if(tts!=null)tts.stop();if(checkSelfPermission(Manifest.permission.RECORD_AUDIO)!=PackageManager.PERMISSION_GRANTED){requestPermissions(new String[]{Manifest.permission.RECORD_AUDIO},7);return;}if(!SpeechRecognizer.isRecognitionAvailable(this)){status("Chưa có dịch vụ nhận giọng nói; dùng nút điều khiển");return;}final int epoch=recognitionEpoch;recognizer=SpeechRecognizer.createSpeechRecognizer(this);recognizer.setRecognitionListener(new RecognitionListener(){
  public void onResults(Bundle b){if(epoch!=recognitionEpoch||!foreground)return;ArrayList<String> values=b.getStringArrayList(SpeechRecognizer.RESULTS_RECOGNITION);cancelRecognition();RobotIntent intent=values==null||values.isEmpty()?null:RobotIntent.parse(values.get(0));robot.execute(intent,r->{showResult(r);if(ttsReady&&foreground)tts.speak(r.optBoolean("ok")?"Dạ, ESP32 đã nhận lệnh":"Không thực hiện được. "+r.optString("message"),TextToSpeech.QUEUE_FLUSH,null,"robot");});}
  public void onError(int code){if(epoch==recognitionEpoch){cancelRecognition();status("Không nhận được giọng nói ("+code+")");}}
  public void onReadyForSpeech(Bundle b){}public void onBeginningOfSpeech(){}public void onRmsChanged(float f){}public void onBufferReceived(byte[] b){}public void onEndOfSpeech(){}public void onPartialResults(Bundle b){}public void onEvent(int e,Bundle b){}
 });Intent i=new Intent(RecognizerIntent.ACTION_RECOGNIZE_SPEECH).putExtra(RecognizerIntent.EXTRA_LANGUAGE_MODEL,RecognizerIntent.LANGUAGE_MODEL_FREE_FORM).putExtra(RecognizerIntent.EXTRA_LANGUAGE,"vi-VN").putExtra(RecognizerIntent.EXTRA_MAX_RESULTS,1);recognizer.startListening(i);status("Đang nghe lệnh xe riêng…");}
 @Override public void status(String value){state.setText(value==null?"Có lỗi; kiểm tra kết nối":value);if(talk!=null)talk.setText(client!=null&&client.listening()?"Gửi câu nói":"Nói");}
 @Override public void ready(boolean yes){connected=yes;status(yes?"Đã kết nối Tiểu Trí":"Đã ngắt Tiểu Trí");}
 @Override public void text(String who,String value){String old=history.getText().toString();if(old.length()>8000)old=old.substring(old.length()-5000);history.setText(old+"\n\n"+who+": "+value);}
 @Override public void activation(String value){activation.setText(value);}
 @Override public void robotState(JSONObject s){JSONObject v=s.optJSONObject("vehicle");robotState.setText("IP: "+robot.address()+"\nFirmware: "+s.optString("version","—")+"\n"+(v==null?"Chưa đọc motor":(v.optBoolean("armed")?"MOTOR ĐÃ MỞ":"MOTOR ĐANG KHÓA")+"\nSTOP: "+v.optBoolean("estop")+"\nPWM sau/trước: "+v.optInt("rear_pwm")+" / "+v.optInt("front_pwm")+"\n"+v.optString("reason")));}
 @Override public void robotMessage(String value){if(result!=null)result.setText(value);}
 @Override protected void onActivityResult(int request,int code,Intent data){super.onActivityResult(request,code,data);if(code==RESULT_OK&&data!=null&&updater!=null&&(request==101||request==102))updater.selected(request,data.getData());}
 @Override public void onRequestPermissionsResult(int r,String[] p,int[] g){super.onRequestPermissionsResult(r,p,g);status(g.length>0&&g[0]==PackageManager.PERMISSION_GRANTED?"Đã cấp mic. Bấm Nói để bắt đầu.":"Chưa có quyền mic; có thể dùng nhập chữ.");}
 @Override protected void onStart(){super.onStart();foreground=true;if(robot!=null)robot.resume();}
 @Override protected void onStop(){foreground=false;cancelRecognition();if(tts!=null)tts.stop();if(client!=null)client.disconnect();if(robot!=null)robot.suspend();super.onStop();}
 @Override protected void onDestroy(){health.removeCallbacks(poll);if(updater!=null)updater.close();if(client!=null)client.destroy();if(robot!=null)robot.close();if(tts!=null)tts.shutdown();super.onDestroy();}
}
