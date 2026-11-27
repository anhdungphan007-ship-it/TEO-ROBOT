package vn.teorobot.phone;
import org.json.*;
import java.net.URI;
final class Protocol {
 static String secureUrl(String value,String scheme){
  try {URI u=new URI(value.trim());if(!scheme.equals(u.getScheme())||u.getHost()==null||u.getRawUserInfo()!=null||u.getFragment()!=null)throw new IllegalArgumentException();return u.toString();}
  catch(Exception e){throw new IllegalArgumentException("Địa chỉ phải dùng "+scheme+", không chứa tài khoản hoặc fragment");}
 }
 static String hello(){return "{\"type\":\"hello\",\"version\":1,\"transport\":\"websocket\",\"features\":{\"mcp\":false},\"audio_params\":{\"format\":\"opus\",\"sample_rate\":16000,\"channels\":1,\"frame_duration\":60}}";}
 static String listen(String session,String state,String text)throws JSONException{
  JSONObject j=new JSONObject().put("session_id",session).put("type","listen").put("state",state);
  if("start".equals(state))j.put("mode","manual");if(text!=null)j.put("text",text);return j.toString();
 }
 static String abort(String session)throws JSONException{return new JSONObject().put("session_id",session).put("type","abort").toString();}
 static int rate(JSONObject hello)throws JSONException{
  if(!"websocket".equals(hello.optString("transport")))throw new JSONException("Transport không hỗ trợ");
  JSONObject a=hello.optJSONObject("audio_params");if(a==null||!"opus".equals(a.optString("format","opus"))||a.optInt("channels",1)!=1)throw new JSONException("Âm thanh máy chủ không hỗ trợ");
  int r=a.optInt("sample_rate",24000);if(r!=8000&&r!=12000&&r!=16000&&r!=24000&&r!=48000)throw new JSONException("Sample rate không hỗ trợ");return r;
 }
}
