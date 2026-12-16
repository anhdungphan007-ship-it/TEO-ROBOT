// Lightweight rectangles only. All LVGL calls run on its timer or under display
// lock.
static lv_obj_t *TeoRect(lv_obj_t *parent, int x, int y, int w, int h) {
  auto o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, lv_color_hex(0x29d9ed), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(o, 8, 0);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  return o;
}
void LcdDisplay::TeoSetupFace() {
  if (teo_motor_timer_) {
    lv_timer_delete(teo_motor_timer_);
    teo_motor_timer_ = nullptr;
  }
  lv_obj_add_flag(status_bar_, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(content_, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(teo_motor_label_, LV_OBJ_FLAG_HIDDEN);
  auto screen = lv_screen_active();
  lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
  teo_face_root_ = lv_obj_create(screen);
  lv_obj_remove_style_all(teo_face_root_);
  lv_obj_set_size(teo_face_root_, width_, height_ - 22);
  lv_obj_set_pos(teo_face_root_, 0, 0);
  lv_obj_set_style_bg_color(teo_face_root_, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(teo_face_root_, LV_OPA_COVER, 0);
  lv_obj_remove_flag(teo_face_root_, LV_OBJ_FLAG_SCROLLABLE);
  teo_eye_l_ = TeoRect(teo_face_root_, 22, 43, 30, 36);
  teo_eye_r_ = TeoRect(teo_face_root_, 76, 43, 30, 36);
  teo_mouth_ = TeoRect(teo_face_root_, 48, 99, 32, 4);
  auto font = static_cast<LvglTheme *>(current_theme_)->text_font()->font();
  auto label = [&](lv_obj_t *parent, int x, int y) {
    auto o = lv_label_create(parent);
    lv_obj_set_width(o, width_ - 8);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_style_text_font(o, font, 0);
    lv_obj_set_style_text_color(o, lv_color_white(), 0);
    return o;
  };
  teo_panel_ = TeoRect(screen, 0, 18, width_, height_ - 40);
  lv_obj_set_style_bg_color(teo_panel_, lv_color_hex(0x101f30), 0);
  teo_panel_label_ = label(teo_panel_, 4, 2);
  teo_bar_ = label(screen, 3, 0);
  teo_radar_ = lv_obj_create(teo_panel_);
  lv_obj_remove_style_all(teo_radar_);
  lv_obj_set_pos(teo_radar_, 2, 26);
  lv_obj_set_size(teo_radar_, 124, 90);
  lv_obj_remove_flag(teo_radar_, LV_OBJ_FLAG_SCROLLABLE);
  for (int diameter : {34, 66, 102}) {
    auto arc = lv_arc_create(teo_radar_);
    lv_obj_set_pos(arc, 61 - diameter / 2, 72 - diameter / 2);
    lv_obj_set_size(arc, diameter, diameter);
    lv_arc_set_bg_angles(arc, 180, 360);
    lv_obj_set_style_arc_width(arc, 1, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, lv_color_hex(0x385775), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(arc, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_remove_style(arc, nullptr, LV_PART_KNOB);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
  }
  teo_beam_ = lv_line_create(teo_radar_);
  lv_obj_set_style_line_color(teo_beam_, lv_color_hex(0x29d9ed), 0);
  lv_obj_set_style_line_width(teo_beam_, 2, 0);
  for (auto &dot : teo_dot_) dot = TeoRect(teo_radar_, 0, 0, 5, 5);
  for (int n=0;n<4;++n) teo_wheels_[n] = TeoRect(teo_panel_, 84 + n%2*17, 48 + n/2*24, 12, 17);
  teo_disc_ = TeoRect(teo_panel_, 87, 62, 29, 29);
  lv_obj_set_style_radius(teo_disc_, LV_RADIUS_CIRCLE, 0);
  teo_wave_ = TeoRect(teo_panel_, 5, 92, 2, 7);
  teo_meter_ = TeoRect(teo_panel_, 4, 108, 2, 5);
  lv_obj_add_flag(teo_panel_, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_parent(chat_message_label_, screen);
  lv_obj_set_pos(chat_message_label_, 2, height_ - 20);
  lv_obj_set_size(chat_message_label_, width_ - 4, 20);
  lv_obj_set_style_text_font(
      chat_message_label_,
      static_cast<LvglTheme *>(current_theme_)->text_font()->font(), 0);
  lv_obj_set_style_text_color(chat_message_label_, lv_color_white(), 0);
  lv_obj_set_style_text_align(chat_message_label_, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_anim_duration(chat_message_label_, 3500, 0);
  lv_obj_remove_flag(chat_message_label_, LV_OBJ_FLAG_HIDDEN);
  lv_label_set_text(chat_message_label_, "TÈO v1.2.5");
  teo_motor_timer_ = lv_timer_create(
      [](lv_timer_t *timer) {
        static_cast<LcdDisplay *>(lv_timer_get_user_data(timer))->TeoTickFace();
      },
      80, this);
}
void LcdDisplay::TeoTickFace() {
  try {
    auto v = TeoFace::Snapshot();
    auto now = esp_timer_get_time() / 1000;
    const auto m = TeoMotor::Snapshot();
    using namespace TeoFace;
    using teo::NavMode;
    const bool speech = v.mode == Listening || v.mode == Speaking || v.mode == Thinking;
    const auto page = Pick(Selection(), m.mode == NavMode::Emergency || TeoFull::Halted() ||
      !strcmp(m.reason,"LEDC error") || !strcmp(m.reason,"mat_echo_hoac_du_lieu_cu") ||
      !strcmp(m.reason,"vat_can_phia_truoc") || v.mode == Error,
      m.mode == NavMode::Auto || m.mode == NavMode::Scan || m.mode == NavMode::Avoid,
      speech, v.mode == TeoFace::Music, m.mode == NavMode::Sleep);
    if (teo_page_ != page) {
      teo_page_ = page;
      teo_ui_at_ = 0;
      const bool face = ShowsFace(page);
      if (face) { lv_obj_add_flag(teo_panel_, LV_OBJ_FLAG_HIDDEN); lv_obj_remove_flag(teo_face_root_, LV_OBJ_FLAG_HIDDEN); }
      else { lv_obj_remove_flag(teo_panel_, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(teo_face_root_, LV_OBJ_FLAG_HIDDEN); }
      if (page == Radar) lv_obj_remove_flag(teo_radar_, LV_OBJ_FLAG_HIDDEN);
      else lv_obj_add_flag(teo_radar_, LV_OBJ_FLAG_HIDDEN);
      for (auto w : teo_wheels_) if (page == Motor) lv_obj_remove_flag(w, LV_OBJ_FLAG_HIDDEN);
                                  else lv_obj_add_flag(w, LV_OBJ_FLAG_HIDDEN);
      for (auto w : {teo_disc_,teo_wave_}) if (page == MusicPage) lv_obj_remove_flag(w, LV_OBJ_FLAG_HIDDEN);
                                           else lv_obj_add_flag(w, LV_OBJ_FLAG_HIDDEN);
      if (page == System) lv_obj_remove_flag(teo_meter_, LV_OBJ_FLAG_HIDDEN);
      else lv_obj_add_flag(teo_meter_, LV_OBJ_FLAG_HIDDEN);
    }
    const int period = page == Sleep ? 400 : speech ? 160 : (page == System || page == Clock) ? 1000 : 100;
    if (now - teo_ui_at_ >= period) {
      teo_ui_at_ = now;
      ++teo_frames_;
      char txt[180];
      if (ShowsFace(page)) {
        int expression = page == Warning ? 16 : page == Sleep ? 11 : v.mode == Speaking ? 9 :
                         v.mode == Listening ? 8 : v.mode == Thinking ? 7 : std::clamp(v.emotion,0,17);
        const auto f = shapes[expression];
        const auto blink = expression != 11 && now % 4300 < 100;
        const int gaze = EyeLook() ? EyeLook() : std::clamp((90-TeoFull::ServoAngle())/8,-8,8);
        const int l = blink ? 3 : f.left, r = blink ? 3 : f.right;
        const int mouth = v.level && expression == 9 ? std::clamp(4 + v.level / 7, 4, 21) : f.mouth;
        if (teo_eye_h_ != 1000*expression + l || teo_glance_ != gaze || teo_mouth_h_ != mouth) {
          teo_eye_h_ = 1000*expression+l; teo_glance_=gaze; teo_mouth_h_=mouth;
          lv_obj_set_size(teo_eye_l_, f.width, l); lv_obj_set_size(teo_eye_r_, f.width, r);
          lv_obj_set_pos(teo_eye_l_, 22+gaze, 60-l/2+f.tilt);
          lv_obj_set_pos(teo_eye_r_, 76+gaze, 60-r/2-f.tilt);
          lv_obj_set_style_radius(teo_eye_l_, f.radius, 0);
          lv_obj_set_style_radius(teo_eye_r_, f.radius, 0);
          lv_obj_set_size(teo_mouth_, f.mouth_width, mouth);
          lv_obj_set_pos(teo_mouth_, 64-f.mouth_width/2, 103-mouth/2);
        }
        int color = expression == 16 ? 0xf87171 : EyeColor() >= 0 ? EyeColor() :
                    expression == 7 ? 0xffc048 : 0x29d9ed;
        if (color != teo_face_color_) {
          teo_face_color_=color;
          for (auto o : {teo_eye_l_,teo_eye_r_,teo_mouth_}) lv_obj_set_style_bg_color(o,lv_color_hex(color),0);
        }
      } else {
        if (page == Radar) {
          const int x[]={-51,-47,-36,-19,0,19,36,47,51};
          const int y[]={-9,-21,-36,-47,-51,-47,-36,-21,-9};
          const int beam=std::clamp((170-TeoFull::ServoAngle()+10)/20,0,8);
          teo_beam_points_[0]={61,72};
          teo_beam_points_[1]={static_cast<decltype(teo_beam_points_[0].x)>(61+x[beam]),static_cast<decltype(teo_beam_points_[0].x)>(72+y[beam])};
          lv_line_set_points(teo_beam_,teo_beam_points_,2);
          for (int n=0;n<9;++n) {
            auto dot=teo_dot_[n];
            auto sample=m.sweep.samples[n];
            if (!sample.at) { lv_obj_add_flag(dot,LV_OBJ_FLAG_HIDDEN); continue; }
            lv_obj_remove_flag(dot,LV_OBJ_FLAG_HIDDEN);
            const int cm=std::min(120,sample.cm);
            lv_obj_set_pos(dot,61+x[n]*cm/120,72+y[n]*cm/120);
            lv_obj_set_style_bg_color(dot,lv_color_hex(!sample.Fresh(now,4500) ? 0x64748b :
               cm<25 ? 0xf87171 : cm<45 ? 0xfacc15 : 0x4ade80),0);
          }
          snprintf(txt,sizeof(txt),"RADAR %d° %s\nPWM %d/%d  %s",TeoFull::ServoAngle(),
              m.mode==NavMode::Scan ? "QUÉT" : "AUTO",m.left,m.right,
              m.choice<4 ? "←" : m.choice>4 ? "→" : "↑");
        } else if (page == Motor) {
          snprintf(txt,sizeof(txt),"4 BÁNH · %s\nĐặt %d%%\nL %d%% R %d%%\n%lld ms  %s",m.mode==NavMode::Manual?"MANUAL":"AUTO",
              m.speed,m.left,m.right,static_cast<long long>(m.remaining),m.locked?"Khóa":"Sẵn");
          for (int i=0;i<4;++i) {
            const int output=i%2 ? m.right : m.left;
            lv_obj_set_style_bg_color(teo_wheels_[i],lv_color_hex(output && (now/200)%2 ? 0x29d9ed : 0x385775),0);
          }
        } else if (page == Clock) {
          std::time_t t=std::time(nullptr)+25200;
          std::tm local{};
          if (t>1700000000 && gmtime_r(&t,&local))
            std::strftime(txt,sizeof(txt),"UTC+7\n%H:%M:%S\n%a %d/%m/%Y",&local);
          else snprintf(txt,sizeof(txt),"ĐỒNG HỒ\nChưa đồng bộ");
        } else if (page == MusicPage) {
          const auto music = TeoFull::MusicSnapshot();
          snprintf(txt,sizeof(txt),"ÂM NHẠC\n%s\n%s\nPCM %d",
            music.active ? (music.paused ? "Tạm dừng" : music.pcm ? "Đang phát" : "Chờ PCM") : "Chưa phát",
            music.active ? music.title : "", v.level);
          lv_obj_set_width(teo_wave_,std::clamp(2+v.level,2,108));
          lv_obj_set_style_bg_color(teo_disc_,lv_color_hex((now/200)%2?0x29d9ed:0x385775),0);
        } else {
          const auto free=heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
          wifi_ap_record_t ap{};
          const bool wifi=esp_wifi_sta_get_ap_info(&ap)==ESP_OK;
          snprintf(txt,sizeof(txt),"TÈO v1.2.5\nSRAM %u/%uK\nLargest %uK\nPSRAM %uK\nWi-Fi %d dBm\nUptime %lus",
            unsigned(free/1024), unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)/1024),
            unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)/1024),
            unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)/1024),wifi?ap.rssi:0,
            static_cast<unsigned long>(now/1000));
          lv_obj_set_width(teo_meter_,std::clamp(int(free/1024),2,112));
        }
        if (strcmp(lv_label_get_text(teo_panel_label_),txt)) lv_label_set_text(teo_panel_label_,txt);
      }
    }
    if (now - teo_fps_at_ >= 1000) {
      teo_fps_=static_cast<int>(teo_frames_*1000/std::max<int64_t>(1,now-teo_fps_at_));
      teo_frames_=0; teo_fps_at_=now;
      PublishDisplay(page,teo_fps_);
      wifi_ap_record_t ap{};
      const bool wifi=esp_wifi_sta_get_ap_info(&ap)==ESP_OK;
      char bar[72];
      snprintf(bar,sizeof(bar),"%s %s %s %s",
        wifi?"WiFi":"--",m.online?"AI":"OFF",v.mode==Listening?"MIC":v.mode==Speaking||v.mode==TeoFace::Music?"LOA":"--",
        m.mode==NavMode::Auto?"AUTO":m.mode==NavMode::Manual?"MAN":"");
      if (strcmp(lv_label_get_text(teo_bar_),bar)) lv_label_set_text(teo_bar_,bar);
    }
    if (now - teo_text_check_ >= 400) {
      teo_text_check_ = now;
      const char *warning = nullptr;
      if (page == Warning) {
        if (TeoFull::Halted() || m.mode == NavMode::Emergency)
          warning = "Dừng khẩn cấp";
        else if (!strcmp(m.reason, "mat_echo_hoac_du_lieu_cu"))
          warning = "Mất dữ liệu cảm biến";
        else if (!strcmp(m.reason, "vat_can_phia_truoc"))
          warning = "Vật cản phía trước";
        else if (!strcmp(m.reason, "LEDC error"))
          warning = "Lỗi điều khiển PWM";
        else
          warning = "Cảnh báo hệ thống";
      }
      std::string line = warning ? std::string(warning) :
          now - v.text_at > 15000 ? TeoFull::Status() : std::string(v.text);
      if (line != teo_line_text_) {
        teo_line_text_ = line;
        auto font =
            static_cast<LvglTheme *>(current_theme_)->text_font()->font();
        auto wide =
            lv_text_get_width(line.c_str(), line.size(), font, 0) > width_ - 4;
        lv_label_set_long_mode(chat_message_label_,
                               wide ? LV_LABEL_LONG_SCROLL_CIRCULAR
                                    : LV_LABEL_LONG_CLIP);
        lv_label_set_text(chat_message_label_, line.c_str());
      }
    }
  } catch (...) {
    ESP_LOGW(TAG, "Face telemetry allocation failed; keep current frame");
  }
}
void LcdDisplay::SetStatus(const char *text) { TeoFace::Text(text); }
