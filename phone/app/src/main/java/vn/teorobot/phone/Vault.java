package vn.teorobot.phone;
import android.content.*;import android.security.keystore.*;import android.util.Base64;
import java.security.KeyStore;import javax.crypto.*;import javax.crypto.spec.GCMParameterSpec;
final class Vault {
 private static final String ALIAS="teo_phone_settings";
 private final SharedPreferences prefs;
 Vault(Context c){prefs=c.getSharedPreferences("private_settings",Context.MODE_PRIVATE);}
 private javax.crypto.SecretKey key()throws Exception{KeyStore s=KeyStore.getInstance("AndroidKeyStore");s.load(null);if(!s.containsAlias(ALIAS)){KeyGenerator g=KeyGenerator.getInstance("AES","AndroidKeyStore");g.init(new KeyGenParameterSpec.Builder(ALIAS,KeyProperties.PURPOSE_ENCRYPT|KeyProperties.PURPOSE_DECRYPT).setBlockModes(KeyProperties.BLOCK_MODE_GCM).setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build());g.generateKey();}return (javax.crypto.SecretKey)s.getKey(ALIAS,null);}
 void save(String value)throws Exception{Cipher c=Cipher.getInstance("AES/GCM/NoPadding");c.init(Cipher.ENCRYPT_MODE,key());String v=Base64.encodeToString(c.getIV(),Base64.NO_WRAP)+":"+Base64.encodeToString(c.doFinal(value.getBytes(java.nio.charset.StandardCharsets.UTF_8)),Base64.NO_WRAP);if(!prefs.edit().putString("settings",v).commit())throw new Exception("Không lưu được cấu hình");}
 String load()throws Exception{String v=prefs.getString("settings","");if(v.isEmpty())return "{}";String[] p=v.split(":",2);Cipher c=Cipher.getInstance("AES/GCM/NoPadding");c.init(Cipher.DECRYPT_MODE,key(),new GCMParameterSpec(128,Base64.decode(p[0],Base64.NO_WRAP)));return new String(c.doFinal(Base64.decode(p[1],Base64.NO_WRAP)),java.nio.charset.StandardCharsets.UTF_8);}
}
