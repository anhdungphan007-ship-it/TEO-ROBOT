#include "teo_face.h"
#include <nvs.h>
#include "teo_ota.h"
#include "teo_public_policy.h"
#include "teo_http_policy.h"
#include "teo_full.h"
#include <strings.h>
#include "application.h"
#include "audio_codec.h"
#include "board.h"
#include "display.h"
#include "mcp_server.h"
#include "settings.h"
#include "teo_audio.h"
#include "teo_boot_hash.h"
#include "teo_motor.h"
#include "teo_motor_policy.h"
#include "teo_ota_policy.h"
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <esp_app_desc.h>
#include <esp_crt_bundle.h>
#include <esp_flash.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#include <esp_log.h>
#include <esp_ota_ops.h>
#include <esp_psram.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <map>
#include <mbedtls/base64.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <wifi_station.h>
extern const char teo_ota_pub_start[] asm("_binary_teo_ota_public_pem_start");
namespace {
std::atomic<bool> busy{false}, check_now{false}, install_now{false},
    auto_install{true}, manual_pending{false};
std::atomic<bool> ups_attested{false};
std::atomic<int64_t> power_until{0}, last_stt{0};
std::atomic<int> boot_verified{-1};
std::mutex mu;
// OTA persistence is fallible; NVS errors must never abort the robot.
bool Save(const char* key,int32_t value,const char* text=nullptr) noexcept {
 nvs_handle_t h=0;esp_err_t err=nvs_open("teo_ota_v111",NVS_READWRITE,&h);
 if(err==ESP_OK){err=text?nvs_set_str(h,key,text):nvs_set_i32(h,key,value);if(err==ESP_OK)err=nvs_commit(h);nvs_close(h);}
 if(err!=ESP_OK)ESP_LOGW("TeoOTA","NVS save failed key=%s err=%s; current session remains safe",key,esp_err_to_name(err));
 return err==ESP_OK;
}
std::string PendingVersion(){nvs_handle_t h=0;if(nvs_open("teo_ota_v111",NVS_READONLY,&h)!=ESP_OK)return {};char value[32]={};size_t n=sizeof(value);auto err=nvs_get_str(h,"pending_version",value,&n);nvs_close(h);return err==ESP_OK?std::string(value):std::string();}
std::string state = "Chưa kiểm tra";
int progress = 0;
constexpr const char *layout =
    "e350bc219885248da335e74c9fed6ce36f5eb07f4e6bc8018f43591d38695f6f";
std::string Hex(const uint8_t *data, size_t n) {
  std::string out;
  out.reserve(n * 2);
  char b[3];
  for (size_t i = 0; i < n; i++) {
    snprintf(b, 3, "%02x", data[i]);
    out += b;
  }
  return out;
}
void State(const std::string &s, int p = -1) noexcept {
 try {
  std::lock_guard<std::mutex> lock(mu);
  state = s;
  if (p >= 0)
    progress = p;
  Application::GetInstance().Schedule([s]() {
    Board::GetInstance().GetDisplay()->SetChatMessage("system", s.c_str());
  });
  ESP_LOGI("TeoOTA", "%s (%d%%)", s.c_str(), progress);
 }catch(...){ESP_LOGW("TeoOTA","Status update allocation failed; OTA error is nonfatal");}
}
void SafeError(const char* message) noexcept {
 ESP_LOGW("TeoOTA","%s",message);
 try{State(message);}catch(...){ESP_LOGW("TeoOTA","No memory for UI error; continue safely");}
}
std::string ReadState() {
  std::lock_guard<std::mutex> lock(mu);
  return state;
}
// No allocating C++ callback, no exception crossing ESP-IDF's C HTTP stack.
struct Http {
  esp_http_client_handle_t h=nullptr;
  char *current=nullptr,*location=nullptr;
  bool ok=false,header_error=false;
  int64_t deadline=esp_timer_get_time()+20000000;
  teo_http::Bounds bounds;
  Http(const std::string& url,const std::string&) noexcept {
    current=static_cast<char*>(heap_caps_malloc(teo_http::MaxUrl+1,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    location=static_cast<char*>(heap_caps_malloc(teo_http::MaxUrl+1,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!current||!location||!teo_http::TxBytes(url.c_str())){ESP_LOGW("TeoOTA","HTTP PSRAM/URL allocation rejected");return;}
    memcpy(current,url.c_str(),url.size()+1);
    for(int redirect=0;redirect<=4;redirect++){
      if(esp_timer_get_time()>deadline)return;
      // Trusted hosts only; test policy also rejects CR/LF and userinfo hosts.
      if(!Allowed(current)){ESP_LOGW("TeoOTA","Untrusted HTTPS redirect");return;}
      size_t tx=teo_http::TxBytes(current);if(!tx)return;
      bounds={};header_error=false;location[0]=0;
      esp_http_client_config_t c={};c.url=current;c.crt_bundle_attach=esp_crt_bundle_attach;
      c.timeout_ms=8000;c.disable_auto_redirect=true;c.buffer_size=teo_http::RxBytes;c.buffer_size_tx=tx;c.user_data=this;
      c.event_handler=[](esp_http_client_event_t* e) noexcept ->esp_err_t {
        auto self=static_cast<Http*>(e->user_data);
        if(e->event_id==HTTP_EVENT_ON_HEADER&&e->header_key&&e->header_value){
          size_t key=strnlen(e->header_key,teo_http::MaxHeaders+1),value=strnlen(e->header_value,teo_http::MaxHeaders+1);
          if(!self->bounds.Header(key,value)){self->header_error=true;return ESP_FAIL;}
          if(!strcasecmp(e->header_key,"Location")){
            if(value>teo_http::MaxUrl){self->header_error=true;return ESP_FAIL;}
            memcpy(self->location,e->header_value,value+1);
          }
        }
        return ESP_OK;
      };
      ESP_LOGI("TeoOTA","HTTP redirect=%d url_bytes=%u TX=%u RX=%u internal=%u largest=%u",redirect,unsigned(strlen(current)),unsigned(tx),unsigned(teo_http::RxBytes),unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)));
      h=esp_http_client_init(&c);if(!h)return;
      if(esp_http_client_set_header(h,"User-Agent","TEO-public-OTA")!=ESP_OK||esp_http_client_set_header(h,"Accept","application/octet-stream")!=ESP_OK){Close();return;}
      auto err=esp_http_client_open(h,0);
      if(err!=ESP_OK){ESP_LOGW("TeoOTA","HTTP open failed err=%s; keeping current app",esp_err_to_name(err));Close();return;}
      auto len=esp_http_client_fetch_headers(h);int status=esp_http_client_get_status_code(h);
      if(len<0||header_error){ESP_LOGW("TeoOTA","HTTP headers rejected status=%d bytes=%u",status,unsigned(bounds.headers));Close();return;}
      if(status==200){ok=true;return;}
      Close();
      if((status==301||status==302||status==303||status==307||status==308)&&redirect<4&&Allowed(location)){
        memcpy(current,location,strlen(location)+1);continue;
      }
      ESP_LOGW("TeoOTA","HTTP status=%d or redirect limit; no reboot",status);return;
    }
  }
  static bool Allowed(const char* url) noexcept {
    for(auto host:{"https://api.github.com/","https://github.com/","https://release-assets.githubusercontent.com/","https://objects.githubusercontent.com/"})
      if(!strncmp(url,host,strlen(host))&&!strpbrk(url,"\r\n "))return true;
    return false;
  }
  void Close() noexcept {ok=false;if(h){esp_http_client_close(h);esp_http_client_cleanup(h);h=nullptr;}}
  ~Http(){Close();heap_caps_free(current);heap_caps_free(location);}
  bool Ok()const noexcept{return ok;}
  bool Complete()const noexcept{return h&&esp_http_client_is_complete_data_received(h);}
  int Read(char*b,int n) noexcept{return ok&&esp_timer_get_time()<=deadline?esp_http_client_read(h,b,n):-1;}
};
bool Text(const std::string& url,std::string& out) noexcept {
  char* body=static_cast<char*>(heap_caps_malloc(teo_http::MaxBody+1,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if(!body)return false;
  bool success=false;
  try {
    Http h(url,"");size_t used=0;teo_http::Bounds bounds;
    if(h.Ok())for(;;){
      char chunk[512];int n=h.Read(chunk,sizeof(chunk));if(n<0)break;
      if(!n){if(h.Complete()){body[used]=0;out.assign(body,used);success=true;}break;}
      if(!bounds.Body(n)){ESP_LOGW("TeoOTA","Manifest exceeds %u bytes",unsigned(teo_http::MaxBody));break;}
      memcpy(body+used,chunk,n);used+=n;
    }
  }catch(...){ESP_LOGW("TeoOTA","HTTP/body allocation failed safely");}
  heap_caps_free(body);return success;
}
std::map<std::string,std::string> Verify(const std::string&);
bool Latest(std::map<std::string,std::string>& out) noexcept {
  // GitHub resolves only a published non-prerelease Stable release. Avoid retaining
  // the entire release JSON/assets tree while opening a second TLS connection.
  try {
    std::string text;
    if(!Text("https://github.com/anhdungphan007-ship-it/TEO-ROBOT/releases/latest/download/manifest.json",text))return false;
    auto m=Verify(text);
    if(!teo_public::ReleaseAllowed(false,false,m.at("release"),m.at("version"))||m.at("channel")!="stable")return false;
    out=std::move(m);return true;
  }catch(const std::exception& e){ESP_LOGW("TeoOTA","Manifest/signature rejected: %s",e.what());}
   catch(...){ESP_LOGW("TeoOTA","Manifest allocation/unknown failure; continue AI");}
  return false;
}
std::map<std::string, std::string> Verify(const std::string &text) {
  std::unique_ptr<cJSON, decltype(&cJSON_Delete)> j(cJSON_Parse(text.c_str()),
                                                    cJSON_Delete);
  if (!j || !cJSON_IsObject(j.get()))
    throw std::runtime_error("Manifest JSON không hợp lệ");
  std::map<std::string, std::string> m;
  for (auto &f : teo_ota::Fields()) {
    int matches = 0;
    for (auto item = j->child; item; item = item->next)
      if (item->string && f == item->string)
        matches++;
    if (matches != 1) {
      throw std::runtime_error("Manifest thiếu hoặc trùng trường");
    }
    auto item = cJSON_GetObjectItemCaseSensitive(j.get(), f.c_str());
    if (f == "size" || f == "assets_size" || f == "flash_bytes" ||
        f == "psram_bytes") {
      if (!cJSON_IsNumber(item) || item->valuedouble < 1 ||
          item->valuedouble > 16777216 ||
          item->valuedouble != static_cast<int64_t>(item->valuedouble))
        throw std::runtime_error("Số manifest không hợp lệ");
      m[f] = std::to_string(static_cast<int64_t>(item->valuedouble));
    } else if (f == "deploy") {
      if (!cJSON_IsBool(item))
        throw std::runtime_error("deploy không hợp lệ");
      m[f] = cJSON_IsTrue(item) ? "true" : "false";
    } else {
      if (!cJSON_IsString(item) || !item->valuestring || strlen(item->valuestring)>512)
        throw std::runtime_error("Trường manifest không hợp lệ");
      m[f] = item->valuestring;
    }
  }
  auto sig = cJSON_GetObjectItemCaseSensitive(j.get(), "signature");
  if (!cJSON_IsString(sig) || !sig->valuestring || strlen(sig->valuestring)!=344)
    throw std::runtime_error("Thiếu chữ ký");
  auto canonical = teo_ota::Canonical(m);
  if (canonical.empty())
    throw std::runtime_error("Canonical không hợp lệ");
  std::array<uint8_t, 512> signature{};
  size_t siglen = 0;
  if (mbedtls_base64_decode(signature.data(), signature.size(), &siglen,
                            reinterpret_cast<const uint8_t *>(sig->valuestring),
                            strlen(sig->valuestring)) != 0 ||
      siglen != 256)
    throw std::runtime_error("Chữ ký không hợp lệ");
  uint8_t hash[32];
  mbedtls_sha256(reinterpret_cast<const uint8_t *>(canonical.data()),
                 canonical.size(), hash, 0);
  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);
  int result = mbedtls_pk_parse_public_key(
      &pk, reinterpret_cast<const uint8_t *>(teo_ota_pub_start),
      strlen(teo_ota_pub_start) + 1);
  if (!result && mbedtls_pk_get_bitlen(&pk) == 2048)
    result = mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, hash, sizeof(hash),
                               signature.data(), siglen);
  else
    result = -1;
  mbedtls_pk_free(&pk);
  if (result)
    throw std::runtime_error("Xác minh chữ ký thất bại");
  return m;
}
std::string FlashHash(uint32_t offset, size_t len) {
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  std::array<uint8_t, 1024> b;
  bool ok = true;
  for (size_t done = 0; done < len;) {
    size_t n = std::min(b.size(), len - done);
    if (esp_flash_read(esp_flash_default_chip, b.data(), offset + done, n) !=
        ESP_OK) {
      ok = false;
      break;
    }
    mbedtls_sha256_update(&sha, b.data(), n);
    done += n;
  }
  uint8_t digest[32];
  mbedtls_sha256_finish(&sha, digest);
  mbedtls_sha256_free(&sha);
  return ok ? Hex(digest, 32) : "";
}
bool BootLayout() {
 auto a=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0,nullptr);
 auto b=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_1,nullptr);
 auto n=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_NVS,"nvs");
 uint32_t size=0;
 return a&&b&&n&&n->address==0x9000&&n->size==0x6000&&esp_flash_get_size(esp_flash_default_chip,&size)==ESP_OK&&size==16777216&&esp_psram_get_size()==8388608&&teo_http::Slots(a->address,b->address,a->size,b->size);
}
extern const char embedded_start[] asm("_binary_teo_assets_bin_start");
extern const char embedded_end[] asm("_binary_teo_assets_bin_end");
bool EmbeddedAssetsValid(){uint8_t digest[32];size_t n=embedded_end-embedded_start;if(n!=322459)return false;mbedtls_sha256(reinterpret_cast<const uint8_t*>(embedded_start),n,digest,0);return Hex(digest,32)=="45e97ec886ceedde7666dd1c266f5417feef63083c7273852f02592253e84e2d";}
bool Layout() {
  auto a = esp_partition_find_first(ESP_PARTITION_TYPE_APP,
                                    ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
  auto b = esp_partition_find_first(ESP_PARTITION_TYPE_APP,
                                    ESP_PARTITION_SUBTYPE_APP_OTA_1, nullptr);
  uint32_t flash_size = 0;
  return esp_flash_get_size(esp_flash_default_chip, &flash_size) == ESP_OK &&
         flash_size == 16777216 && esp_psram_get_size() == 8388608 && a && b &&
         a->address == 0x20000 && b->address == 0x620000 &&
         a->size == 0x600000 && b->size == 0x600000 &&
         FlashHash(0x8000, 3072) == layout &&
         EmbeddedAssetsValid();
}
bool Boot() {
  return TEO_BOOT_BYTES > 0 && FlashHash(0, TEO_BOOT_BYTES) == TEO_BOOT_SHA;
}
bool Quiet() {
  auto &app = Application::GetInstance();
  auto state = app.GetDeviceState();
  return esp_timer_get_time() - last_stt.load() > 5000000 &&
         esp_timer_get_time() - TeoAudio::LastOutput() > 1500000 &&
         TeoMotor::Idle() && !TeoAudio::Busy() &&
         (state == kDeviceStateIdle || state == kDeviceStateListening) &&
         !app.IsVoiceDetected() && !TeoFull::MediaActive() && app.GetAudioService().IsIdle();
}
bool Install(const std::map<std::string, std::string> &m) {
  if (!Layout() || !Boot())
    throw std::runtime_error(
        "Cần nạp USB bootloader rollback đúng bản, giữ partition/NVS");
  if (esp_timer_get_time() > power_until && (!ups_attested.load() || esp_reset_reason()==ESP_RST_BROWNOUT))
    throw std::runtime_error(
        "Cần nói: xác nhận nguồn ổn định. Không có cảm biến đo pin");
  if (!Quiet())
    throw std::runtime_error("Chờ kết thúc hội thoại/âm thanh");
  if (!TeoMotor::BeginMaintenance(3)) {
    throw std::runtime_error("Đang bận bảo trì");
  }
  busy = true;
  if (!TeoFull::PauseConversation())
    throw std::runtime_error("Không vào được trạng thái dừng hội thoại");
  if (!teo_http::Resources(
          heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
          heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
          heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT))) {
    SafeError("RAM thay đổi trước khi tải OTA; giữ firmware hiện tại");
    busy = false;
    manual_pending = false;
    TeoMotor::EndMaintenance(3);
    return false;
  }
  const auto part = esp_ota_get_next_update_partition(nullptr);
  const auto running = esp_ota_get_running_partition();
  size_t expected = std::stoul(m.at("size"));
  if (!part || part == running || expected > part->size ||
      expected < sizeof(esp_app_desc_t) + 32)
    throw std::runtime_error("Slot OTA không phù hợp");
  auto prefix = std::string("https://github.com/anhdungphan007-ship-it/"
                            "TEO-ROBOT/releases/download/") +
                m.at("release") + "/";
  if (m.at("url").rfind(prefix, 0) != 0) {
    throw std::runtime_error("URL firmware ngoài repo đã ký");
  }
  auto file = m.at("url").substr(prefix.size());
  if (file.find_first_of("/?#") != std::string::npos ||
      file != "teo-xiaozhi-vn-" + m.at("version") + "-app.bin")
    throw std::runtime_error("Tên firmware không hợp lệ");
  Http http(m.at("url"), "");
  if(!http.Ok())throw std::runtime_error("Không mở được HTTP/TLS; giữ app đang chạy");
  esp_ota_handle_t handle = 0;
  if (esp_ota_begin(part, expected, &handle) != ESP_OK)
    throw std::runtime_error("Không mở được slot OTA");
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  std::array<char, 2048> b;
  size_t received = 0;
  teo_ota::Transfer transfer(expected);
  bool ok = true;
  int last = -1;
  while (received < expected) {
    int n = http.Read(b.data(), std::min(b.size(), expected - received));
    if (n <= 0 || !transfer.Add(n) ||
        esp_ota_write(handle, b.data(), n) != ESP_OK) {
      ok = false;
      break;
    }
    mbedtls_sha256_update(&sha, reinterpret_cast<uint8_t *>(b.data()), n);
    received += n;
    int percent = 100 * received / expected;
    if (percent / 5 != last) {
      last = percent / 5;
      State("Đang tải firmware " + std::to_string(percent) + "%", percent);
    }
  }
  char extra;
  int trailing = ok ? http.Read(&extra, 1) : -1;
  uint8_t hash[32];
  mbedtls_sha256_finish(&sha, hash);
  mbedtls_sha256_free(&sha);
  if (!ok || !transfer.Done(Hex(hash, 32) == m.at("sha256"), trailing == 0)) {
    esp_ota_abort(handle);
    throw std::runtime_error(
        "Tải bị gián đoạn hoặc sai SHA256/kích thước; giữ app đang chạy");
  }
  if (esp_ota_end(handle) != ESP_OK)
    throw std::runtime_error("Image ESP32 không hợp lệ");
  esp_app_desc_t desc = {};
  if (esp_ota_get_partition_description(part, &desc) != ESP_OK ||
      m.at("version") != desc.version || m.at("project") != desc.project_name)
    throw std::runtime_error("Image không khớp phiên bản/project đã ký");
  if (esp_ota_set_boot_partition(part) != ESP_OK) {
    throw std::runtime_error("Không chọn được app mới");
  }
  State("Đã xác minh, khởi động lại", 100);
  vTaskDelay(pdMS_TO_TICKS(500));
  Save("pending_version",0,m.at("version").c_str());
  esp_restart();
  return true;
}
void Console(void *) {
  char line[512];
  for (;;) {
    if (!fgets(line, sizeof(line), stdin)) {
      clearerr(stdin);
      vTaskDelay(pdMS_TO_TICKS(250));
      continue;
    }
    if (!strcmp(line, "TEO_MIC_TEST\n") || !strcmp(line, "TEO_MIC_TEST\r\n")) {
      Application::GetInstance().Schedule([]() {
        try {
          TeoAudio::AuthorizeSerialTest(1);
          TeoAudio::StartCapture(5);
          ESP_LOGI(
              "TeoAudio",
              "WAV test đã yêu cầu qua Serial; đọc khóa tải ở dòng tiếp theo");
        } catch (const std::exception &e) {
          ESP_LOGE("TeoAudio", "%s", e.what());
        }
      });
      continue;
    }
    char side = 0;
    char extra = 0;
    int duty = 0;
    int test_hz = 15000;
    const int fields = sscanf(line, "TEO_MOTOR_TEST %c %d %d %c",
                              &side, &duty, &test_hz, &extra);
    if (fields >= 2) {
      char tail = 0;
      const bool legacy = fields == 2 &&
          sscanf(line, "TEO_MOTOR_TEST %c %d %c", &side, &duty, &tail) == 2;
      if ((!legacy && fields != 3) || (side != 'L' && side != 'R') ||
          !TeoMotor::StartSerialDiagnostic(side == 'L', duty, test_hz))
        ESP_LOGW("TeoMotor", "Serial: TEO_MOTOR_TEST L/R 20/30/40 [500/1000/5000/15000]");
      continue;
    }
    if (!strcmp(line, "TEO_MOTOR_STOP\n") || !strcmp(line, "TEO_MOTOR_STOP\r\n")) {
      TeoMotor::Stop();
      continue;
    }
    int hz = 0;
    if (sscanf(line, "TEO_DAC_TEST %d", &hz) == 1 &&
        (hz == 440 || hz == 1000)) {
      Application::GetInstance().Schedule([hz]() {
        try {
          TeoAudio::AuthorizeSerialTest(2);
          TeoAudio::StartTone(hz);
        } catch (const std::exception &e) {
          ESP_LOGE("TeoAudio", "%s", e.what());
        }
      });
      continue;
    }
    if(!strcmp(line,"TEO_OTA_UPS_STABLE\n")||!strcmp(line,"TEO_OTA_UPS_STABLE\r\n")){
      ups_attested=Save("ups_attested",1);
      ESP_LOGI("TeoOTA","UPS attestation saved; voltage is not measured");
    }
    memset(line,0,sizeof(line));
  }
}
void Worker(void *) {
  const auto boot_at = esp_timer_get_time();
  try{boot_verified = Boot() ? 1 : 0;}catch(...){boot_verified=0;}
  ESP_LOGI("TeoOTA", "Rollback bootloader hash match=%d", boot_verified.load());
  int64_t next = boot_at+teo_http::BootGraceUs;
  unsigned failures=0;
  unsigned manual_retries = 0;
  int64_t manual_retry_at = 0;
  constexpr unsigned max_manual_retries = 3;
  auto assets=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_ANY,"assets");
  if(!assets)ESP_LOGW("TeoOTA","No separate assets partition: using signed app-embedded assets; no write at0xA20000");
  bool health_done = false;
  std::map<std::string, std::string> candidate;
  for (;;) {
    auto now = esp_timer_get_time();
    try {
    TeoAudio::Tick();
    if (!health_done && now - boot_at > 60000000) {
      esp_ota_img_states_t image_state = ESP_OTA_IMG_UNDEFINED;
      auto running = esp_ota_get_running_partition();
      if (esp_ota_get_state_partition(running, &image_state) == ESP_OK &&
          image_state == ESP_OTA_IMG_PENDING_VERIFY) {
        bool healthy =
            BootLayout() && Boot() && Board::GetInstance().GetDisplay() &&
            Board::GetInstance().GetAudioCodec() &&
            heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) >
                20000;
        if (healthy) {
          if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
            auto expected=PendingVersion();
            State(expected==esp_app_get_description()->version?"Cập nhật thành công; phiên bản "+expected:"Firmware qua kiểm tra sức khỏe khởi động");
            Save("pending_version",0,"");
            Application::GetInstance().Schedule([](){TeoFace::Priority(TeoOta::Screen().c_str(),15000);});
            health_done = true;
          }
        } else if (now - boot_at > 120000000) {
          TeoMotor::BeginMaintenance(3);
          esp_ota_mark_app_invalid_rollback_and_reboot();
        }
      } else
        health_done = true;
    }
      if (now - boot_at >= teo_http::BootGraceUs &&
          ((check_now.load() && now >= manual_retry_at) ||
           (auto_install.load() && now >= next))) {
        if (!WifiStation::GetInstance().IsConnected()) {
          next = now + teo_http::BackoffUs(failures++);
          manual_retry_at = next;
          if (check_now.load() && ++manual_retries >= max_manual_retries) {
            check_now = false;
            install_now = false;
            manual_pending = false;
            manual_retries = 0;
            manual_retry_at = 0;
          }
          State("Chưa có mạng cho TeoOTA GitHub");
        } else if (Quiet() && TeoMotor::BeginMaintenance(3)) {
          const bool manual = check_now.exchange(false);
          busy = true;
          const auto before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
          const bool stopped = TeoFull::PauseConversation();
          const auto free = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
          const auto largest = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
          const auto psram = heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
          const bool ready = stopped &&
                             teo_http::Resources(free, largest, psram);
          ESP_LOGI("TeoOTA", "GitHub Stable RAM: internal=%u/%u largest=%u/%u PSRAM=%u/%u",
                   unsigned(free), unsigned(teo_http::MinInternal),
                   unsigned(largest), unsigned(teo_http::MinLargest),
                   unsigned(psram), unsigned(teo_http::MinPsram));
          ESP_LOGI("TeoOTA", "Pause acknowledged=%d internal before=%u delta=%d stack_min=%u",
                   stopped, unsigned(before), int(free) - int(before),
                   unsigned(uxTaskGetStackHighWaterMark(nullptr)));
          std::map<std::string,std::string> m;
          bool success=false;
          if(ready){State("Đang kiểm tra GitHub Stable",0);success=Latest(m);}
          if(success){
            failures=0;next=now+1800000000LL;
            manual_retry_at = 0;
            if(teo_ota::Compatible(m,esp_app_get_description()->version,"stable")&&Layout()){
              candidate=std::move(m);State("Có firmware mới: "+candidate.at("version"));
            }else{candidate.clear();install_now=false;State(!Layout()?"Phân vùng/assets không khớp gói OTA; giữ cấu hình":teo_ota::Parse(m.at("version")).valid&&teo_ota::Cmp(m.at("version"),esp_app_get_description()->version)<=0?"Đang sử dụng phiên bản Stable mới nhất; không tải lại":"Bản mới không được phép triển khai hoặc không tương thích");}
          }else{
            candidate.clear();next=now+teo_http::BackoffUs(failures++);
            if (manual && ++manual_retries < max_manual_retries) {
              check_now = true;
              manual_retry_at = now + 30000000;
              State(ready ? "TeoOTA GitHub thất bại; sẽ thử lại"
                          : "TeoOTA thiếu RAM; sẽ thử lại");
            } else {
              install_now = false;
              manual_retries = 0;
              manual_retry_at = 0;
              State(ready ? "TeoOTA GitHub thất bại"
                          : "TeoOTA thiếu RAM sau kiểm tra");
            }
          }
          busy=false;TeoMotor::EndMaintenance(3);
          if (!install_now.load()) {
            manual_retries = 0;
            manual_pending = false;
          }
        } // Busy voice/motor: retain request, never interrupt a spoken turn.
      }
      if ((install_now.load() || auto_install.load()) && !candidate.empty()) {
        if (!health_done) {
          State("Chờ hoàn tất kiểm tra sức khỏe sau khởi động");
        } else if (!Quiet()) {
          if (install_now.load())
            State("Chờ kết thúc hội thoại để cập nhật");
        } else if (now > power_until && (!ups_attested.load() || esp_reset_reason()==ESP_RST_BROWNOUT)) {
          State("Cần xác nhận nguồn ổn định trước khi cài; không đo phần trăm "
                "pin");
          // Allow the user to provide the existing voice power confirmation.
          manual_pending = false;
        } else {
          const bool manual = install_now.exchange(false);
          if (manual)
            manual_pending = true;
          if (!Install(candidate)) {
            candidate.clear();
            next = now + teo_http::BackoffUs(failures++);
            if (manual && manual_retries++ < 2)
              check_now = install_now = manual_pending = true;
            else
              manual_retries = 0;
            manual_retry_at = next;
          }
        }
      }
    } catch (const std::exception &e) {
      SafeError(e.what());
      next=now+teo_http::BackoffUs(failures++);
      busy = false;
      TeoMotor::EndMaintenance(3);
      install_now = false;
      manual_pending = false;
      candidate.clear();
    } catch(...) {
      ESP_LOGW("TeoOTA","Unknown OTA allocation failure: safe recovery, no reboot");
      next=now+teo_http::BackoffUs(failures++);busy=false;TeoMotor::EndMaintenance(3);install_now=false;manual_pending=false;candidate.clear();
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
} // namespace
namespace TeoOta {
bool Busy() { return busy.load(); }
bool BlocksConversation() { return Busy() || manual_pending.load(); }
std::string Screen() {
  std::lock_guard<std::mutex> lock(mu);
  return state + " " + std::to_string(progress) + "%";
}
std::string Status() {
  return std::string("Phiên bản ") + esp_app_get_description()->version + "; " +
         ReadState() + "; tự cài: " + (auto_install ? "bật" : "tắt") +
         "; bootloader rollback: " +
         (boot_verified.load() == 1   ? "đã khớp"
          : boot_verified.load() == 0 ? "chưa khớp"
                                      : "đang kiểm tra") +
         "; nguồn GitHub Public, chỉ Stable; nguồn điện: " + std::string(ups_attested ? "UPS được người dùng xác nhận, không phải đo pin" : "chưa xác minh") +
         ".";
}
void ObserveStt(const std::string &text) {
  last_stt = esp_timer_get_time();
  TeoAudio::ObserveStt(text);
  auto s = teo::Normalize(text);
  if(teo_public::CheckVoice(text)){RequestInstall();}
  if(s=="ups duy trì nguồn ổn định cho cập nhật"){ups_attested=Save("ups_attested",1);}
  if (s == "xác nhận nguồn ổn định" || s == "nguồn điện ổn định")
    power_until = esp_timer_get_time() + 120000000;
}
void RequestCheck() { RequestInstall(); }
void RequestInstall() {
  if (manual_pending.exchange(true))
    return;
  TeoMotor::Stop();
  TeoFull::Request("stop");
  State("Yêu cầu OTA: dừng motor/media; chờ an toàn và nguồn UPS đã xác nhận");
  install_now = true;
  check_now = true;
}
void Init() {
  xTaskCreate(Console, "teo_ota_provision", 4096, nullptr, 2, nullptr);
  Settings s("teo_ota_v111", false);
  auto_install = s.GetInt("auto_install", 1) != 0;
  ups_attested = s.GetInt("ups_attested",0) != 0;
  if (xTaskCreate(Worker, "teo_signed_ota", 10240, nullptr, 3, nullptr) !=
      pdPASS)
    State("Không tạo được task OTA; không tự cài");
}
void RegisterTools() {
  auto &m = McpServer::GetInstance();
  m.AddTool("self.ota.ups_confirm", "Chỉ gọi khi người dùng xác nhận rõ UPS cung cấp nguồn ổn định cho OTA lâu dài; không phải phép đo điện áp. Lưu một lần, không tự suy diễn.", PropertyList({Property("confirmed",kPropertyTypeBoolean)}), [](const PropertyList& p)->ReturnValue {bool yes=p["confirmed"].value<bool>();if(!Save("ups_attested",yes?1:0))throw std::runtime_error("Không lưu được xác nhận UPS");ups_attested=yes;return Status();});
  m.AddTool("self.ota.status",
            "Đọc phiên bản, trạng thái kiểm tra/cài OTA thực. Không tự nói cập "
            "nhật thành công khi chưa reboot và xác minh.",
            PropertyList(),
            [](const PropertyList &) -> ReturnValue { return Status(); });
  m.AddTool("self.ota.check",
            "Kiểm tra GitHub Public Stable và tự cài bản mới đã ký khi dừng/motor khóa/nguồn đủ điều kiện. Kết quả bất "
            "đồng bộ, gọi status để đọc kết quả thực.",
            PropertyList(), [](const PropertyList &) -> ReturnValue {
              RequestCheck();
              return std::string("Đã yêu cầu kiểm tra; chưa có kết quả. ") +
                     Status();
            });
  m.AddTool("self.ota.install",
            "Chỉ khi người dùng yêu cầu cập nhật. Cần bản mới có chữ ký, không "
            "đang hội thoại, motor dừng và nguồn đã được đảm bảo. Không có đo pin.",
            PropertyList(), [](const PropertyList &) -> ReturnValue {
              RequestInstall();
              return std::string("Đã yêu cầu cập nhật Stable; sẽ hoãn nếu nguồn chưa được đảm bảo.");
            });
  m.AddTool("self.ota.auto_install",
            "Bật/tắt tự cài bản mới theo yêu cầu người dùng; kiểm tra định kỳ "
            "chỉ chạy khi bật. Cần nguồn đã xác nhận cho phiên cài hoặc UPS đã được xác nhận.",
            PropertyList({Property("enabled", kPropertyTypeBoolean)}),
            [](const PropertyList &p) -> ReturnValue {
              auto_install = p["enabled"].value<bool>();
              if(!Save("auto_install",auto_install?1:0))throw std::runtime_error("Không lưu được lựa chọn Auto OTA");
              return Status();
            });
  m.AddTool("self.ota.channel",
            "Chỉ dùng kênh Stable, không nhận "
            "prerelease.",
            PropertyList({Property("channel", kPropertyTypeString)}),
            [](const PropertyList &p) -> ReturnValue {
              auto c = p["channel"].value<std::string>();
              if (c != "stable")
                throw std::runtime_error("Chỉ cho phép Stable trong bản Public OTA");
              if(!Save("channel",0,c.c_str()))throw std::runtime_error("Không lưu được kênh OTA");
              RequestCheck();
              return std::string("Đã lưu kênh ") + c;
            });
}
} // namespace TeoOta
