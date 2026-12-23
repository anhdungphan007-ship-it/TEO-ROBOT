// Fixed160x128. Hardware MADCTL rotation only; no rotated framebuffer/GIF/FFT.
#include "boards/bread-compact-wifi-lcd/teo_face_policy.h"
#include "boards/bread-compact-wifi-lcd/teo_sensor_policy.h"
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
  static_assert(teo_face::Bounds());
  if (teo_motor_timer_)
    lv_timer_delete(teo_motor_timer_);
  auto screen = lv_screen_active();
  lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
  lv_obj_add_flag(container_, LV_OBJ_FLAG_HIDDEN);
  teo_face_root_ = lv_obj_create(screen);
  lv_obj_remove_style_all(teo_face_root_);
  lv_obj_set_pos(teo_face_root_, 0, 0);
  lv_obj_set_size(teo_face_root_, 160, 108);
  lv_obj_set_style_bg_color(teo_face_root_, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(teo_face_root_, LV_OPA_COVER, 0);
  lv_obj_remove_flag(teo_face_root_, LV_OBJ_FLAG_SCROLLABLE);
  teo_eye_l_ = TeoRect(teo_face_root_, teo_face::EyeLX, teo_face::EyeY,
                       teo_face::EyeW, teo_face::EyeH);
  teo_eye_r_ = TeoRect(teo_face_root_, teo_face::EyeRX, teo_face::EyeY,
                       teo_face::EyeW, teo_face::EyeH);
  teo_mouth_ = TeoRect(teo_face_root_, teo_face::MouthX, teo_face::MouthY,
                       teo_face::MouthW, 4);
  lv_obj_set_pos(chat_message_label_, 2, teo_face::FooterY);
  lv_obj_set_size(chat_message_label_, 156, teo_face::FooterH);
  lv_obj_set_style_text_font(
      chat_message_label_,
      static_cast<LvglTheme *>(current_theme_)->text_font()->font(), 0);
  lv_obj_set_style_text_color(chat_message_label_, lv_color_white(), 0);
  lv_obj_set_style_text_align(chat_message_label_, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_base_dir(chat_message_label_, LV_BASE_DIR_LTR, 0);
  lv_obj_set_style_anim_duration(chat_message_label_, 3500, 0);
  lv_label_set_text(chat_message_label_, "TÈO v1.2.5 Testing");
  teo_motor_timer_ = lv_timer_create(
      [](lv_timer_t *t) {
        static_cast<LcdDisplay *>(lv_timer_get_user_data(t))->TeoTickFace();
      },
      80, this);
}
void LcdDisplay::TeoTickFace() {
  if (TeoFace::ServoSettling()) return;
  try {
    auto v = TeoFace::Snapshot();
    const int64_t now = esp_timer_get_time() / 1000;
    const auto mode = !v.online   ? TeoFace::Disconnected
                      : v.blocked ? TeoFace::Blocked
                      : v.moving  ? TeoFace::Moving
                                  : v.mode;
    // Uneven blink cycle, occasional double blink. No additional task.
    const int64_t phase = now % 11000;
    const bool blink = (phase < 120) || (phase >= 4620 && phase < 4740) ||
                       (phase >= 4830 && phase < 4910) || v.emotion == 4;
    const int glance = teo_sensor::PupilShift(v.servo);
    const int eye_h = blink                       ? 3
                      : mode == TeoFace::Thinking ? 24
                      : mode == TeoFace::Blocked  ? 20
                      : v.emotion == 1            ? 28
                                                  : 34;
    const int mouth_h = (v.mode == TeoFace::Speaking && v.level > 0)
                            ? std::clamp(3 + v.level / 7, 3, 16)
                        : v.emotion == 1 ? 7
                                         : 3;
    if (teo_eye_h_ != eye_h) {
      teo_eye_h_ = eye_h;
      for (auto o : {teo_eye_l_, teo_eye_r_}) {
        lv_obj_set_height(o, eye_h);
        lv_obj_set_y(o, 50 - eye_h / 2);
      }
    }
    if (teo_glance_ != glance) {
      teo_glance_ = glance;
      lv_obj_set_x(teo_eye_l_, teo_face::EyeLX + glance);
      lv_obj_set_x(teo_eye_r_, teo_face::EyeRX + glance);
    }
    if (teo_mouth_h_ != mouth_h) {
      teo_mouth_h_ = mouth_h;
      lv_obj_set_height(teo_mouth_, mouth_h);
      lv_obj_set_y(teo_mouth_, 87 - mouth_h / 2);
    }
    const int color = mode == TeoFace::Disconnected ? 0x768394
                      : mode == TeoFace::Blocked    ? 0xff645d
                      : mode == TeoFace::Moving     ? 0x66e879
                      : mode == TeoFace::Thinking   ? 0xffc048
                      : mode == TeoFace::Listening  ? 0x80e6ff
                                                    : 0x29d9ed;
    if (teo_face_color_ != color) {
      teo_face_color_ = color;
      for (auto o : {teo_eye_l_, teo_eye_r_, teo_mouth_})
        lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    }
    if (now - teo_text_check_ >= 400) {
      teo_text_check_ = now;
      std::string line = TeoMotor::Moving()        ? TeoMotor::Status()
                         : now - v.text_at > 15000 ? TeoFull::Status()
                                                   : std::string(v.text);
      for (auto &c : line)
        if (c == '\n' || c == '\r')
          c = ' ';
      if (line != teo_line_text_) {
        teo_line_text_ = line;
        const auto font =
            static_cast<LvglTheme *>(current_theme_)->text_font()->font();
        const bool wide =
            lv_text_get_width(line.c_str(), line.size(), font, 0) > 156;
        lv_label_set_long_mode(chat_message_label_,
                               wide ? LV_LABEL_LONG_SCROLL_CIRCULAR
                                    : LV_LABEL_LONG_CLIP);
        lv_label_set_text(chat_message_label_, line.c_str());
      }
    }
  } catch (...) {
    ESP_LOGW(TAG, "Face telemetry unavailable; retain previous frame");
  }
}
void LcdDisplay::SetStatus(const char *text) { TeoFace::Text(text); }

