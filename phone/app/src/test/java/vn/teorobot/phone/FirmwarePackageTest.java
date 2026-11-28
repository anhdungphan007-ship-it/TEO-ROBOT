package vn.teorobot.phone;
import org.junit.Test;import static org.junit.Assert.*;import org.json.*;import java.security.*;import java.util.*;import java.nio.charset.StandardCharsets;
public class FirmwarePackageTest {
 static byte[] image(){byte[] b=new byte[512];b[0]=(byte)0xe9;b[12]=9;b[32]=0x32;b[33]=0x54;b[34]=(byte)0xcd;b[35]=(byte)0xab;System.arraycopy("0.3.1".getBytes(StandardCharsets.US_ASCII),0,b,48,5);System.arraycopy("teo-robot-n16r8".getBytes(StandardCharsets.US_ASCII),0,b,80,15);return b;}
 static String pem(PublicKey k){return "-----BEGIN PUBLIC KEY-----\n"+Base64.getEncoder().encodeToString(k.getEncoded())+"\n-----END PUBLIC KEY-----\n";}
 static String hex(byte[] bytes){StringBuilder s=new StringBuilder();for(byte b:bytes)s.append(String.format(Locale.US,"%02x",b&255));return s.toString();}
 static JSONObject sign(byte[] image,PrivateKey key)throws Exception{String sha=FirmwarePackage.digest(image);Signature s=Signature.getInstance("SHA256withRSA");s.initSign(key);s.update(("esp32s3-n16r8|0.3.1|"+image.length+"|"+sha).getBytes(StandardCharsets.UTF_8));return new JSONObject().put("board","esp32s3-n16r8").put("version","0.3.1").put("size",image.length).put("sha256",sha).put("signature",hex(s.sign()));}
 @Test public void signatureChecksumBoardSizeAndImageCompatibility()throws Exception{
  KeyPairGenerator gen=KeyPairGenerator.getInstance("RSA");gen.initialize(2048);KeyPair key=gen.generateKeyPair();byte[] b=image();JSONObject m=sign(b,key.getPrivate());FirmwarePackage.verify(m,b,pem(key.getPublic()));
  byte[] changed=b.clone();changed[400]^=1;reject(m,changed,pem(key.getPublic()));
  reject(m,b,pem(gen.generateKeyPair().getPublic()));
  JSONObject wrong=new JSONObject(m.toString()).put("board","esp32c3");reject(wrong,b,pem(key.getPublic()));
  wrong=new JSONObject(m.toString()).put("size",b.length+1);reject(wrong,b,pem(key.getPublic()));
  wrong=new JSONObject(m.toString()).put("version","0.3.0-diag1");reject(wrong,b,pem(key.getPublic()));
  changed=b.clone();changed[12]=5;reject(sign(changed,key.getPrivate()),changed,pem(key.getPublic()));
  changed=b.clone();changed[80]='x';reject(sign(changed,key.getPrivate()),changed,pem(key.getPublic()));
 }
 static void reject(JSONObject m,byte[] b,String key)throws Exception{try{FirmwarePackage.verify(m,b,key);fail("Invalid OTA accepted");}catch(IllegalArgumentException|java.security.SignatureException expected){}}
}
