package vn.teorobot.phone;
import java.net.URI;
final class RobotAddress {
 static String normalize(String value){
  try{
   String s=value.trim();if(!s.contains("://"))s="http://"+s;
   URI u=new URI(s);if(!"http".equals(u.getScheme())||u.getHost()==null||u.getUserInfo()!=null||u.getQuery()!=null||u.getFragment()!=null||!(u.getPath().isEmpty()||"/".equals(u.getPath()))||u.getPort()==0||u.getPort()>65535)throw new Exception();
   String[] parts=u.getHost().split("\\.");if(parts.length!=4)throw new Exception();int[] n=new int[4];
   for(int i=0;i<4;i++){if(!parts[i].matches("0|[1-9][0-9]{0,2}"))throw new Exception();n[i]=Integer.parseInt(parts[i]);if(n[i]>255)throw new Exception();}
   if(!(n[0]==10||n[0]==172&&n[1]>=16&&n[1]<=31||n[0]==192&&n[1]==168))throw new Exception();
   return "http://"+u.getRawAuthority();
  }catch(Exception e){throw new IllegalArgumentException("Nhập IP LAN/AP của ESP32, ví dụ 192.168.4.1 hoặc http://192.168.4.1");}
 }
}
