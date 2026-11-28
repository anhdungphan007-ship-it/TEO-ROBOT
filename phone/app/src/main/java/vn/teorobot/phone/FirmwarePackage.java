package vn.teorobot.phone;
import org.json.*;
import java.nio.charset.StandardCharsets;
import java.security.*;
import java.security.spec.X509EncodedKeySpec;
import java.util.*;
final class FirmwarePackage {
 static final int MAX_SIZE=0x600000;
 static String digest(byte[] data)throws Exception{byte[] hash=MessageDigest.getInstance("SHA-256").digest(data);StringBuilder s=new StringBuilder();for(byte b:hash)s.append(String.format(Locale.US,"%02x",b&255));return s.toString();}
 static byte[] hex(String s){if(!s.matches("[0-9a-f]+")||s.length()%2!=0)throw new IllegalArgumentException("Chuỗi hex không hợp lệ");byte[] b=new byte[s.length()/2];for(int i=0;i<b.length;i++)b[i]=(byte)Integer.parseInt(s.substring(i*2,i*2+2),16);return b;}
 static String field(byte[] b,int start,int length){int end=start;while(end<start+length&&b[end]!=0)end++;return new String(b,start,end-start,StandardCharsets.UTF_8);}
 static void verify(JSONObject m,byte[] image,String pem)throws Exception{
  if(!"esp32s3-n16r8".equals(m.getString("board")))throw new IllegalArgumentException("Sai loại board");
  String version=m.getString("version"),sha=m.getString("sha256"),sig=m.getString("signature");
  if(!version.matches("[0-9]+(?:\\.[0-9]+){1,3}")||version.length()>31)throw new IllegalArgumentException("Phiên bản OTA không tương thích firmware cũ");
  if(image.length<288||image.length>MAX_SIZE||m.getLong("size")!=image.length)throw new IllegalArgumentException("Kích thước firmware không hợp lệ");
  if(!sha.matches("[0-9a-f]{64}")||!sha.equals(digest(image)))throw new IllegalArgumentException("SHA256 không khớp");
  if((image[0]&255)!=0xe9||(image[12]&255)!=9||image[13]!=0||image[32]!=0x32||(image[33]&255)!=0x54||(image[34]&255)!=0xcd||(image[35]&255)!=0xab||!version.equals(field(image,48,32))||!"teo-robot-n16r8".equals(field(image,80,32)))throw new IllegalArgumentException("Ảnh firmware không đúng ESP32-S3/Tèo/phiên bản");
  if(!sig.matches("[0-9a-f]{512}"))throw new IllegalArgumentException("Chữ ký không hợp lệ");
  byte[] der=Base64.getDecoder().decode(pem.replace("-----BEGIN PUBLIC KEY-----","").replace("-----END PUBLIC KEY-----","").replaceAll("\\s",""));
  Signature v=Signature.getInstance("SHA256withRSA");v.initVerify(KeyFactory.getInstance("RSA").generatePublic(new X509EncodedKeySpec(der)));
  v.update((m.getString("board")+"|"+version+"|"+image.length+"|"+sha).getBytes(StandardCharsets.UTF_8));
  if(!v.verify(hex(sig)))throw new IllegalArgumentException("Chữ ký không thuộc khóa OTA hiện tại");
 }
}
