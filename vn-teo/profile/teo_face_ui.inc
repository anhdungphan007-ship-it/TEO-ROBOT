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
  lv_label_set_text(chat_message_label_, "TÈO v1.1.5");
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
    int blink = (now % 4300 < 120) || v.emotion == 4;
    int glance = ((now / 3000) % 3 - 1) * 5;
    int eye_h = blink ? 3
                      : (v.mode == TeoFace::Thinking ? 26
                         : v.emotion == 2            ? 20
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
    if (color != teo_face_color_) {
      teo_face_color_ = color;
      for (auto o : {teo_eye_l_, teo_eye_r_, teo_mouth_})
        lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    }
    if (now - teo_text_check_ >= 400) {
      teo_text_check_ = now;
      std::string line =
          TeoOta::Busy() ? TeoOta::Screen()
                         : (!TeoMotor::Idle() ? TeoMotor::Status()
                                              : (now - v.text_at > 15000
                                                     ? TeoFull::Status()
                                                     : std::string(v.text)));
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
