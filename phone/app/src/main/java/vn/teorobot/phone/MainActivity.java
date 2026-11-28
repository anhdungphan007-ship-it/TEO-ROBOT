package vn.teorobot.phone;
import android.Manifest;import android.app.*;import android.os.*;import android.content.*;import android.content.pm.PackageManager;import android.graphics.Color;import android.net.Uri;import android.text.InputType;import android.view.*;import android.widget.*;
import org.json.*;import java.util.*;
public class MainActivity extends Activity implements Client.Events {
 private VehicleControl vehicle;private Client client;private Vault vault;private JSONObject settings;
 private LinearLayout column;private TextView state,face,history,activation;
 private EditText ota,ws,token,text,dashboard;private Button talk;
 private String device,clientId;private boolean connected=false;
 private int pad(int d){return (int)(d*getResources().getDisplayMetrics().density);}
 private void label(String value){TextView t=new TextView(this);t.setText(value);t.setTextColor(Color.WHITE);t.setTextSize(16);t.setPadding(0,pad(12),0,pad(4));column.addView(t);}
 private TextView output(String value,int size){TextView t=new TextView(this);t.setText(value);t.setTextColor(0xffc9e6f5);t.setTextSize(size);t.setTextIsSelectable(true);t.setPadding(0,pad(8),0,pad(8));column.addView(t);return t;}
 private EditText field(String hint,String value,boolean secret){EditText e=new EditText(this);e.setTextColor(Color.WHITE);e.setHintTextColor(0xffa0b4c5);e.setHint(hint);e.setText(value);e.setSingleLine(true);e.setInputType(secret?InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_PASSWORD:InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);column.addView(e,new LinearLayout.LayoutParams(-1,-2));return e;}
 private Button button(String label,Runnable run){Button b=new Button(this);b.setText(label);b.setAllCaps(false);column.addView(b,new LinearLayout.LayoutParams(-1,-2));b.setOnClickListener(v->{try{run.run();}catch(Exception e){status(e.getMessage()==null?"Có lỗi; thử lại":e.getMessage());}});return b;}
 @Override public void onCreate(Bundle saved){super.onCreate(saved);
  vault=new Vault(this);try{settings=new JSONObject(vault.load());}catch(Exception e){settings=new JSONObject();}
  clientId=settings.optString("client_id",UUID.randomUUID().toString());device=settings.optString("device","");if(device.isEmpty()){byte[] bytes=new byte[5];new java.security.SecureRandom().nextBytes(bytes);StringBuilder s=new StringBuilder("02");for(byte b:bytes)s.append(String.format(Locale.US,":%02x",b&255));device=s.toString();}
  ScrollView scroll=new ScrollView(this);scroll.setBackgroundColor(0xff102337);column=new LinearLayout(this);column.setOrientation(LinearLayout.VERTICAL);column.setPadding(pad(18),pad(18),pad(18),pad(24));scroll.addView(column);setContentView(scroll);
  scroll.setOnApplyWindowInsetsListener((v,i)->{v.setPadding(0,i.getSystemWindowInsetTop(),0,i.getSystemWindowInsetBottom());return i;});
  output("TÈO AI PHONE · 0.1.1 thử nghiệm",22);face=output("(^_^)",48);state=output("Chưa kết nối. Không tự bật mic.",16);
  output("Điện thoại là mic/loa của robot ảo. Âm thanh và chữ gửi đến máy chủ Tiểu Trí mày chọn. Cần Internet; chỉ hoạt động khi ứng dụng ở phía trước. Lệnh xe dùng mục Điều khiển bên dưới; chưa có wake word offline.",14);
  label("1. Máy chủ Tiểu Trí");ota=field("OTA URL (HTTPS)",settings.optString("ota","https://api.tenclass.net/xiaozhi/ota/"),false);
  output("Device ID ảo: "+device+"\nID này riêng cho ứng dụng, không phải MAC của ESP32.",12);
  button("Lấy cấu hình / mã ghép",()->{save();client.discover(ota.getText().toString().trim(),device,clientId,(url,key)->{ws.setText(url);token.setText(key);try{save();}catch(Exception e){status("Không lưu được cấu hình máy chủ");}});});
  activation=output("Nếu được cấp mã, đăng nhập trang quản lý Tiểu Trí của mày để ghép, rồi quay lại bấm Lấy cấu hình lần nữa. App không tự tạo tài khoản hoặc đăng ký trả phí.",14);
  ws=field("WebSocket URL (WSS)",settings.optString("ws",""),false);token=field("Token AI — KHÔNG dùng token Dashboard ESP32",settings.optString("token",""),true);
  button("Kết nối Tiểu Trí",()->{save();client.connect(ws.getText().toString().trim(),token.getText().toString().trim(),device,clientId);});
  button("Ngắt kết nối",()->{client.disconnect();status("Đã ngắt. Mic đã dừng.");});
  label("2. Nói chuyện bằng điện thoại");
  talk=button("Nói",()->{if(vehicle!=null)vehicle.pauseSpeech();if(client.listening()){client.stop();talk.setText("Nói");return;}if(!connected){status("Kết nối Tiểu Trí trước");return;}if(checkSelfPermission(Manifest.permission.RECORD_AUDIO)!=PackageManager.PERMISSION_GRANTED){requestPermissions(new String[]{Manifest.permission.RECORD_AUDIO},7);return;}client.start();talk.setText("Gửi câu nói / Dừng thu");});talk.setEnabled(false);
  button("DỪNG MIC VÀ LOA",()->{client.interrupt();talk.setText("Nói");});
  text=field("Nhập chữ thay mic, tối đa 500 ký tự","",false);button("Gửi chữ cho AI",()->client.text(text.getText().toString()));
  history=output("Hội thoại hiển thị ở đây; không lưu lịch sử vào bộ nhớ.",16);
  button("Xóa nội dung trên màn hình",()->history.setText(""));
  label("3. Dashboard robot ảo ESP32");dashboard=field("Địa chỉ Dashboard",settings.optString("dashboard","http://192.168.4.1"),false);
  button("Mở Dashboard bằng trình duyệt",()->{save();String url=dashboard.getText().toString().trim();Uri u=Uri.parse(url);if(!"http".equals(u.getScheme())&&!"https".equals(u.getScheme()))throw new IllegalArgumentException("Dùng địa chỉ http/https của ESP32");if(u.getHost()==null||u.getUserInfo()!=null)throw new IllegalArgumentException("Địa chỉ không hợp lệ");client.disconnect();startActivity(new Intent(Intent.ACTION_VIEW,u));});
  output("Nên để điện thoại và ESP32 cùng Wi-Fi nhà để vừa có Internet vừa mở Dashboard bằng IP LAN. Hội thoại chạy trên điện thoại, chưa chuyển audio qua ESP32 hoặc đồng bộ biểu cảm vào Dashboard. Firmware v0.2.0 giữ nguyên, không cần nạp lại.",14);
  vehicle=new VehicleControl(this,column,settings,this::status,()->{save();client.disconnect();});
  button("Lưu cấu hình",()->{save();status("Đã lưu cấu hình mã hóa trên máy");});
  client=new Client(this);try{save();}catch(Exception e){status("Không lưu được cấu hình vào Android Keystore");}
 }
 private void save(){try{String o=ota.getText().toString().trim(),w=ws.getText().toString().trim();if(!o.isEmpty())Protocol.secureUrl(o,"https");if(!w.isEmpty())Protocol.secureUrl(w,"wss");settings.put("ota",o).put("ws",w).put("token",token.getText().toString().trim()).put("device",device).put("client_id",clientId).put("dashboard",dashboard.getText().toString().trim());if(vehicle!=null)vehicle.save(settings);vault.save(settings.toString());}catch(Exception e){throw new IllegalArgumentException("Không lưu được cấu hình: "+e.getMessage());}}
 @Override public void status(String s){state.setText(s);face.setText(s.contains("Đang nghe")?"(•‿•)":s.contains("trả lời")?"(^o^)":"(^_^)");if(client!=null&&!client.listening()&&talk!=null)talk.setText("Nói");}
 @Override public void ready(boolean yes){connected=yes;if(talk!=null){talk.setEnabled(yes);talk.setText("Nói");}}
 @Override public void text(String who,String value){String previous=history.getText().toString();if(previous.length()>6000)previous=previous.substring(previous.length()-4000);history.setText(previous+"\n\n"+who+": "+value);}
 @Override public void activation(String value){activation.setText(value);}
 @Override public void onRequestPermissionsResult(int req,String[] permissions,int[] results){super.onRequestPermissionsResult(req,permissions,results);if(req==7)status(results.length>0&&results[0]==PackageManager.PERMISSION_GRANTED?"Đã cấp mic. Bấm Nói để bắt đầu.":"Chưa có quyền mic; dùng nhập chữ hoặc cấp quyền trong Cài đặt Android.");}
 @Override protected void onStart(){super.onStart();if(vehicle!=null)vehicle.resume();}
 @Override protected void onStop(){if(vehicle!=null)vehicle.suspend();if(client!=null){client.disconnect();status("Ứng dụng ra nền: đã dừng mic, loa và kết nối. Bấm Kết nối khi quay lại.");}super.onStop();}
 @Override protected void onDestroy(){if(vehicle!=null)vehicle.close();if(client!=null)client.destroy();super.onDestroy();}
}
