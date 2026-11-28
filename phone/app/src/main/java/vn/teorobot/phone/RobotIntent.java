package vn.teorobot.phone;
import java.text.Normalizer;
import java.util.Locale;
import java.util.regex.*;

/** Conservative compatibility path for servers without MCP, and motion consent gate. */
final class RobotIntent {
 final String action, direction; final int duration;
 RobotIntent(String a,String d,int ms){action=a;direction=d;duration=ms;}
 static String normalize(String value){return Normalizer.normalize(value.toLowerCase(Locale.ROOT),Normalizer.Form.NFD).replaceAll("\\p{M}","").replace('đ','d').replaceAll("[^a-z0-9 ]"," ").trim().replaceAll(" +"," ");}
 static RobotIntent parse(String value){
  if(value==null||value.length()>500)return null;
  String s=normalize(value);
  s=s.replaceFirst("^(?:teo(?: oi)?|robot(?: teo)?)(?: +|$)","").replaceFirst("^(?:lam on|hay) +","");
  if(s.matches("(?:kiem tra )?(?:ket noi robot|trang thai motor|trang thai robot|trang thai xe)")||s.matches("(?:xe|robot|motor)(?: dang)? hoat dong khong"))return new RobotIntent("status","",0);
  // Never turn negation, hypothetical, discussion, a compound or a question into motion.
  if(s.matches(".*\\b(khong|dung co|neu|gia su|vi du|tai sao|lam sao|co nen|co the|hay la|hoac|roi|sau do|va)\\b.*"))return null;
  if(s.matches("(?:dung|dung lai|dung ngay|dung xe|dung motor|stop)(?: ngay)?"))return new RobotIntent("stop","",0);
  if(s.matches("(?:bat|mo) den(?: xe)?"))return new RobotIntent("light","on",0);
  if(s.matches("tat den(?: xe)?"))return new RobotIntent("light","off",0);
  int ms=200;
  Matcher time=Pattern.compile(" (?:trong )?([0-9]+|mot|hai|ba) giay$").matcher(s);
  if(time.find()){
   String n=time.group(1);int seconds;try{seconds=n.equals("mot")?1:n.equals("hai")?2:n.equals("ba")?3:Integer.parseInt(n);}catch(NumberFormatException e){return null;}
   if(seconds<1||seconds>3)return null;ms=seconds*1000;s=s.substring(0,time.start());
  }
  s=s.replaceFirst(" (?:mot chut|chut xiu|chut|nhe|di|giup toi|giup tao)$","");
  String d;
  if(s.matches("(?:tien(?: len)?|di (?:toi|tien)|chay (?:toi|tien))"))d="forward";
  else if(s.matches("(?:lui(?: lai)?|di lui|chay lui)"))d="backward";
  else if(s.matches("(?:(?:quay|xoay|re)(?: sang)? )?trai"))d="left";
  else if(s.matches("(?:(?:quay|xoay|re)(?: sang)? )?phai"))d="right";
  else return null;
  return new RobotIntent("move",d,(d.equals("left")||d.equals("right"))?Math.min(ms,200):ms);
 }
}
