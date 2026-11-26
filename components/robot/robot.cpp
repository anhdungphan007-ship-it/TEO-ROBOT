#include "robot.hpp"
#include <algorithm>
#include <limits>
#include <queue>
namespace teo {
bool MapManager::valid() const {
  return calibrated && width > 0 && height > 0 && width <= 256 &&
         height <= 256 && resolution > 0 &&
         cells.size() == size_t(width * height);
}
std::vector<int> MapManager::path(int start, int goal) const {
  if (!valid() || start < 0 || goal < 0 || start >= width * height ||
      goal >= width * height || cells[start] != 0 || cells[goal] != 0)
    return {};
  const int n = width * height;
  std::vector<int> g(n, INT32_MAX), parent(n, -1);
  std::vector<bool> closed(n, false);
  using Node = std::pair<int, int>;
  std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;
  auto h = [&](int p) {
    return std::abs(p % width - goal % width) +
           std::abs(p / width - goal / width);
  };
  g[start] = 0;
  open.push({h(start), start});
  while (!open.empty()) {
    int p = open.top().second;
    open.pop();
    if (closed[p])
      continue;
    closed[p] = true;
    if (p == goal) {
      std::vector<int> out;
      for (int v = p; v != -1; v = parent[v])
        out.push_back(v);
      std::reverse(out.begin(), out.end());
      return out;
    }
    int x = p % width, y = p / width;
    const int dx[] = {1, -1, 0, 0}, dy[] = {0, 0, 1, -1};
    for (int k = 0; k < 4; k++) {
      int nx = x + dx[k], ny = y + dy[k];
      if (nx < 0 || ny < 0 || nx >= width || ny >= height)
        continue;
      int q = ny * width + nx;
      if (cells[q] != 0 || closed[q] || g[p] + 1 >= g[q])
        continue;
      g[q] = g[p] + 1;
      parent[q] = p;
      open.push({g[q] + h(q), q});
    }
  }
  return {};
}
void Robot::stop() {
  safety.stop();
  motor.stop();
  navigation.destination.clear();
}
std::string Robot::command(const std::string &text) {
  if (text == "Dừng lại" || text == "stop") {
    stop();
    return "Đã dừng; không có đầu ra motor thật";
  }
  if (text == "Đi tới") {
    motor.left = 30;
    motor.right = 30;
  } else if (text == "Đi lùi") {
    motor.left = -30;
    motor.right = -30;
  } else if (text == "Quay trái") {
    motor.left = -20;
    motor.right = 20;
  } else if (text == "Quay phải") {
    motor.left = 20;
    motor.right = -20;
  } else if (text == "Đi đến phòng khách" || text == "Đi đến phòng bếp" ||
             text == "Đi đến phòng Dona" || text == "Đi đến phòng Cà phê" ||
             text == "Quay về vị trí xuất phát") {
    navigation.destination = text;
    motor.stop();
  } else
    return "Lệnh không hỗ trợ; nhận giọng nói chưa kết nối";
  return "MÔ PHỎNG — không điều khiển motor; định vị/an toàn chưa kiểm thử";
}
std::vector<std::string> Scheduler::tick(int64_t epoch, int day_index,
                                         int weekday, int minute) {
  std::vector<std::string> out;
  if (epoch < 1704067200 || weekday < 0 || weekday > 6)
    return out;
  for (auto &e : entries) {
    if (!e.enabled)
      continue;
    if (e.awaiting && epoch >= e.retry_at) {
      out.push_back(e.text + " (nhắc lại)");
      e.awaiting = false;
    }
    if ((e.days & (1 << weekday)) && e.minute == minute &&
        e.last_day != day_index) {
      e.last_day = day_index;
      e.awaiting = true;
      e.retry_at = epoch + 300;
      out.push_back(e.text);
    }
  }
  return out;
}
void Scheduler::acknowledge() {
  for (auto &e : entries)
    e.awaiting = false;
}
} // namespace teo
