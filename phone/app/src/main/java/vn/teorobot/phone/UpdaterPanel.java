package vn.teorobot.phone;
import android.app.*;
import android.content.*;
import android.net.Uri;
import android.os.*;
import android.widget.*;
import org.json.*;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.*;

final class UpdaterPanel {
 static final int PICK_MANIFEST=101,PICK_IMAGE=102;
 private final Activity activity;private final RobotLink link;private final Runnable beforeUpdate;
 private final Handler ui=new Handler(Looper.getMainLooper());private final ExecutorService worker=Executors.newSingleThreadExecutor();
 private final TextView status,files;private final ProgressBar progress;private final Button install;
 private JSONObject manifest;private byte[] image;private boolean closed=false;private int watch=0;
 UpdaterPanel(Activity a,LinearLayout panel,RobotLink robot,Runnable before){
  activity=a;link=robot;beforeUpdate=before;
  status=text(panel,"APK 0.3.1 · Chưa kiểm tra ESP32");files=text(panel,"Chọn manifest.json và firmware OTA .bin cùng một Release. Không chọn merged.bin.");
  button(panel,"Kiểm tra kết nối / phiên bản",()->link.check(r->{JSONObject d=r.optJSONObject("data");status.setText(r.optBoolean("ok")?"IP: "+link.address()+"\nFirmware: "+d.optString("version")+"\nAPK: 0.3.1":r.optString("message"));}));
  button(panel,"Kiểm tra bản cập nhật trên GitHub",()->a.startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse("https://github.com/anhdungphan007-ship-it/TEO-ROBOT/releases"))));
  text(panel,"Repo Private: tải bằng trình duyệt đã đăng nhập GitHub rồi chọn file bên dưới. Không lưu GitHub PAT trong app hoặc ESP32.");
  button(panel,"Chọn manifest.json",()->pick(PICK_MANIFEST,"*/*"));
  button(panel,"Chọn firmware OTA .bin",()->pick(PICK_IMAGE,"*/*"));
  progress=new ProgressBar(a,null,android.R.attr.progressBarStyleHorizontal);progress.setMax(100);panel.addView(progress);
  install=button(panel,"Xác minh và cập nhật",this::verify);
 }
 private TextView text(LinearLayout p,String s){TextView t=new TextView(activity);t.setTextColor(0xffc9e6f5);t.setText(s);t.setPadding(0,12,0,12);p.addView(t);return t;}
 private Button button(LinearLayout p,String s,Runnable action){Button b=new Button(activity);b.setText(s);b.setAllCaps(false);b.setOnClickListener(v->{try{action.run();}catch(Exception e){status.setText(e.getMessage());}});p.addView(b);return b;}
 private void pick(int code,String type){Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT).setType(type).addCategory(Intent.CATEGORY_OPENABLE);activity.startActivityForResult(i,code);}
 static byte[] read(InputStream stream,int max)throws IOException{try(InputStream in=stream;ByteArrayOutputStream out=new ByteArrayOutputStream()){if(in==null)throw new IOException("Không mở được file");byte[] b=new byte[8192];int n;while((n=in.read(b))!=-1){if(out.size()+n>max)throw new IOException("File vượt kích thước cho phép");out.write(b,0,n);}return out.toByteArray();}}
 void selected(int request,Uri uri){if(uri==null)return;status.setText("Đang đọc file đã chọn…");worker.execute(()->{try{
  byte[] data=read(activity.getContentResolver().openInputStream(uri),request==PICK_MANIFEST?32768:FirmwarePackage.MAX_SIZE);
  JSONObject m=request==PICK_MANIFEST?new JSONObject(new String(data,StandardCharsets.UTF_8)):null;
  ui.post(()->{if(closed)return;if(m!=null)manifest=m;else image=data;files.setText((manifest==null?"Chưa có manifest":"Phiên bản mới: "+manifest.optString("version")+"\n"+manifest.optString("changes"))+"\nFirmware: "+(image==null?"chưa chọn":image.length+" byte"));status.setText("Đã đọc file; bấm Xác minh và cập nhật");});
 }catch(Exception e){ui.post(()->{if(!closed)status.setText("Không đọc được file: "+e.getMessage());});}});}
 private void verify(){
  if(manifest==null||image==null){status.setText("Chọn đủ manifest.json và file OTA .bin");return;}
  install.setEnabled(false);final JSONObject m=manifest;final byte[] bytes=image;
  worker.execute(()->{try{
   String key=new String(read(activity.getAssets().open("ota_public.pem"),4096),StandardCharsets.UTF_8);
   FirmwarePackage.verify(m,bytes,key);
   ui.post(()->{if(closed)return;install.setEnabled(true);link.check(r->{if(closed)return;
    JSONObject current=r.optJSONObject("data");
    if(!r.optBoolean("ok")||current==null){status.setText(r.optString("message"));return;}
    if(current.optLong("flash")!=16L*1024*1024||current.optJSONObject("vehicle")==null||!current.optBoolean("storage_ok")){status.setText("Chưa xác nhận được firmware Tèo N16R8/phân vùng dữ liệu tương thích; không OTA");return;}
    new AlertDialog.Builder(activity).setTitle("Cập nhật firmware qua Wi-Fi").setMessage("Hiện tại: "+current.optString("version")+"\nBản mới: "+m.optString("version")+"\nSHA256 và chữ ký đúng khóa OTA hiện tại.\nMotor sẽ dừng và khóa. Giữ nguồn ESP32 ổn định; không Erase Flash.")
     .setNegativeButton("Hủy",null).setPositiveButton("Cập nhật",(d,w)->{beforeUpdate.run();install.setEnabled(false);progress.setProgress(0);status.setText("Đang khóa motor và tải OTA…");link.upload(m,bytes,p->{progress.setProgress(p);status.setText("Tải lên: "+p+"% · chờ ESP32 xác minh");},done->{status.setText(done.optString("message"));install.setEnabled(true);if(done.optBoolean("ok"))watchBoot(m.optString("version"),++watch,0);});}).show();
   });});
  }catch(Exception e){ui.post(()->{if(!closed){install.setEnabled(true);status.setText("Không cập nhật: "+e.getMessage());}});}});
 }
 private void watchBoot(String version,int epoch,int attempt){
  if(closed||epoch!=watch)return;
  if(attempt>=45){status.setText("Chưa xác nhận được firmware mới khởi động. Kiểm tra Wi-Fi/IP và Dashboard; không tự nạp lại.");return;}
  ui.postDelayed(()->{if(closed||epoch!=watch)return;link.check(r->{JSONObject data=r.optJSONObject("data");if(r.optBoolean("ok")&&data!=null&&version.equals(data.optString("version"))&&data.optLong("uptime")>=60){status.setText("Đã xác nhận firmware "+version+" hoạt động trên 60 giây. Motor vẫn khóa; kiểm tra cấu hình trước khi mở lại.");return;}status.setText("Chờ robot khởi động/xác nhận 60 giây… "+(attempt+1));watchBoot(version,epoch,attempt+1);});},2000);
 }
 void close(){closed=true;watch++;worker.shutdownNow();}
}
