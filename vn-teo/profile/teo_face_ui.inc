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
  teo_panel_ = TeoRect(screen, 0, 0, width_, height_ - 22);
  lv_obj_set_style_bg_color(teo_panel_, lv_color_hex(0x101c2e), 0);
  lv_obj_set_style_radius(teo_panel_, 0, 0);
  teo_panel_text_ = lv_label_create(teo_panel_);
  lv_obj_set_width(teo_panel_text_, width_ - 8);
  lv_obj_set_pos(teo_panel_text_, 4, 4);
  lv_obj_set_style_text_font(teo_panel_text_,
      static_cast<LvglTheme *>(current_theme_)->text_font()->font(), 0);
  lv_obj_set_style_text_color(teo_panel_text_, lv_color_white(), 0);
  teo_beam_ = TeoRect(teo_panel_, 62, 116, 4, 4);
  for (auto &dot : teo_sweep_dot_) dot = TeoRect(teo_panel_, 0, 0, 5, 5);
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
  lv_label_set_text(chat_message_label_, "TÈO v1.2.3");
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
    const auto motor = TeoMotor::Snapshot();
    using teo::RunMode;
    using namespace TeoFace;
    auto page = Selection();
    const bool hazard = motor.mode == RunMode::Emergency || TeoFull::Halted() ||
        !strcmp(motor.reason, "vat_can_phia_truoc") || !strcmp(motor.reason, "cam_bien_mat_du_lieu") ||
        !strcmp(motor.reason, "LEDC error") || !strcmp(motor.reason, "khong_co_loi_di");
    if (hazard) page = Warning;
    else if (motor.mode == RunMode::Auto || motor.mode == RunMode::Scan) page = Radar;
    else if (motor.mode == RunMode::Sleep) page = Sleep;
    else if (v.mode == TeoFace::Listening || v.mode == TeoFace::Thinking || v.mode == TeoFace::Speaking)
      page = Conversation;
    else if (v.mode == TeoFace::Music) page = Player;
    else if (page == Auto) page = Face;
    const bool panel = page != Face && page != Conversation && page != Sleep;
    if (teo_screen_ != page) {
      teo_screen_ = page;
      teo_panel_at_ = 0;
      if (panel) {
        lv_obj_add_flag(teo_face_root_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(teo_panel_, LV_OBJ_FLAG_HIDDEN);
      } else {
        lv_obj_add_flag(teo_panel_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(teo_face_root_, LV_OBJ_FLAG_HIDDEN);
      }
    }
    if (panel && now - teo_panel_at_ >= (page == Radar ? 150 : 1000)) {
      teo_panel_at_ = now;
      char line[144];
      auto range = TeoFull::ReadRange();
      if (page == Radar) {
        const int x[] = {-54,-50,-39,-22,0,22,39,50,54};
        const int y[] = {-12,-27,-42,-52,-58,-52,-42,-27,-12};
        const int beam = std::clamp((170 - TeoFull::Angle()) / 20, 0, 8);
        lv_obj_remove_flag(teo_beam_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(teo_beam_, 62 + x[beam], 117 + y[beam]);
        for (int i = 0; i < 9; ++i) {
          auto dot = teo_sweep_dot_[i];
          const auto age = now - motor.sweep.measured[i];
          const auto cm = motor.sweep.cm[i];
          if (cm <= 0 || age > 4500) { lv_obj_add_flag(dot, LV_OBJ_FLAG_HIDDEN); continue; }
          lv_obj_remove_flag(dot, LV_OBJ_FLAG_HIDDEN);
          const int scale = std::clamp(cm, 12, 120);
          lv_obj_set_pos(dot, 62 + x[i]*scale/120, 117 + y[i]*scale/120);
          lv_obj_set_style_bg_color(dot, lv_color_hex(age > 3000 ? 0x64748b :
                                   cm < 25 ? 0xf87171 : cm < 35 ? 0xfacc15 : 0x4ade80), 0);
        }
        snprintf(line, sizeof(line), "RADAR %d°  %d cm\nL:%d G:%d R:%d\nPWM %d/%d   %s",
          TeoFull::Angle(), range.cm, motor.sweep.cm[0], motor.sweep.cm[4], motor.sweep.cm[8],
          motor.left, motor.right, motor.choice < 4 ? "←" : motor.choice > 4 ? "→" : "↑");
      } else {
        for (auto dot : teo_sweep_dot_) lv_obj_add_flag(dot, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(teo_beam_, LV_OBJ_FLAG_HIDDEN);
        if (page == Warning)
          snprintf(line, sizeof(line), "CẢNH BÁO\n%s", (motor.mode == RunMode::Emergency || TeoFull::Halted())
                   ? "Dừng khẩn cấp" : motor.reason);
        else if (page == Motor)
          snprintf(line, sizeof(line), "MOTOR\nĐặt %d%%\nTrái %d%%\nPhải %d%%\nGóc %d°",
                   motor.speed, motor.left, motor.right, TeoFull::Angle());
        else if (page == Clock) {
          std::time_t t = std::time(nullptr) + 7 * 3600;
          std::tm local{};
          if (t > 1700000000 && gmtime_r(&t, &local))
            std::strftime(line, sizeof(line), "TÈO   UTC+7\n%H:%M:%S\n%d/%m/%Y", &local);
          else snprintf(line, sizeof(line), "ĐỒNG HỒ\nChưa đồng bộ");
        } else if (page == Player)
          snprintf(line, sizeof(line), "ÂM NHẠC\n%s\nÂm thanh %d",
                   TeoFull::MediaActive() ? "Nguồn trực tuyến" : "Chưa phát", v.level);
        else {
          wifi_ap_record_t ap{};
          const int rssi = esp_wifi_sta_get_ap_info(&ap) == ESP_OK ? ap.rssi : 0;
          snprintf(line, sizeof(line), "TÈO v1.2.3\nSRAM %u/%uK\nKhối lớn %uK\nPSRAM %uK\nWi-Fi %d dBm",
             unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)/1024),
             unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)/1024),
             unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)/1024),
             unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)/1024), rssi);
        }
        lv_obj_set_style_bg_color(teo_panel_, lv_color_hex(page == Warning ? 0x641e23 : 0x101c2e), 0);
      }
      if (strcmp(lv_label_get_text(teo_panel_text_), line)) lv_label_set_text(teo_panel_text_, line);
    }
    int blink = (now % 4300 < 120) || v.emotion == 4 || page == Sleep;
    int glance = EyeGaze() ? EyeGaze() : std::clamp((90 - TeoFull::Angle()) / 8, -8, 8);
    int eye_h = blink ? 3
                      : (v.mode == TeoFace::Thinking ? 26
                         : v.emotion == 2            ? 20
                         : v.emotion == 5            ? 45
                                                     : 36);
    int mouth_h = (v.level > 0)    ? std::clamp(3 + v.level / 7, 3, 16)
                  : v.emotion == 1 ? 7
                                   : 3;
    if (teo_eye_h_ != eye_h) {
      teo_eye_h_ = eye_h;
      lv_obj_set_height(teo_eye_l_, eye_h);
      lv_obj_set_height(teo_eye_r_, eye_h);
      lv_obj_set_y(teo_eye_l_, 61 - eye_h / 2);
      lv_obj_set_y(teo_eye_r_, 61 - eye_h / 2);
    }
    if (teo_glance_ != glance) {
      teo_glance_ = glance;
      lv_obj_set_x(teo_eye_l_, 22 + glance);
      lv_obj_set_x(teo_eye_r_, 76 + glance);
    }
    if (teo_mouth_h_ != mouth_h) {
      teo_mouth_h_ = mouth_h;
      lv_obj_set_height(teo_mouth_, mouth_h);
      lv_obj_set_y(teo_mouth_, 102 - mouth_h / 2);
    }
    int color = v.mode == TeoFace::Thinking ? 0xffc048
                : v.mode == TeoFace::Music  ? 0x66e879
                : v.emotion == 3            ? 0xff645d
                                            : 0x29d9ed;
    if (EyeColor() >= 0) color = EyeColor();
    if (color != teo_face_color_) {
      teo_face_color_ = color;
      for (auto o : {teo_eye_l_, teo_eye_r_, teo_mouth_})
        lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    }
    if (now - teo_text_check_ >= 400) {
      teo_text_check_ = now;
      std::string line =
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
