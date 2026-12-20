#pragma once

namespace instrument {
struct Size { int w, h; };
struct Area { int left, top, right, bottom; };
constexpr int Px(int size, int percent) { return size * percent / 100; }

// Reserve a whole readout region, including rounding room at both ends.
constexpr Size Fit(Size s, Area a, int w, int h) {
    const int dw = a.right - a.left, dh = a.bottom - a.top;
    const int rw = ((w + 2) * 100 + dw - 1) / dw;
    const int rh = ((h + 2) * 100 + dh - 1) / dh;
    return {s.w > rw ? s.w : rw, s.h > rh ? s.h : rh};
}
constexpr int CenterX(int x, Size s, Area a, int w) {
    return x + (Px(s.w, a.left) + Px(s.w, a.right) - w) / 2;
}
constexpr int CenterY(int y, Size s, Area a, int h) {
    return y + (Px(s.h, a.top) + Px(s.h, a.bottom) - h) / 2;
}

// Insets are measured against the visible art rectangle, not the padded VTF.
inline constexpr Area NetworkHeader[]{{8,6,29,28},{31,6,65,28},{67,6,92,28}};
constexpr Area NetworkLane(bool right, bool full, int row) {
    constexpr int fullTop[]{37,61,78}, fullBottom[]{58,75,92};
    constexpr int compactTop[]{39,68}, compactBottom[]{62,90};
    return {right ? 56 : 9, full ? fullTop[row] : compactTop[row],
            right ? 92 : 44, full ? fullBottom[row] : compactBottom[row]};
}

// Column 0 spans the shelf, 1 and 2 are the paired readouts.
constexpr Area MemoryMetric(bool full, int row, int column = 0) {
    constexpr int fullY[]{6,23,39,55,70,84,96};
    constexpr int compactY[]{9,51,91};
    const int* y = full ? fullY : compactY;
    return {column == 2 ? 62 : 22, y[row], column == 1 ? 59 : 96, y[row+1]};
}
inline constexpr Area ElimTitle{13,6,78,15}, ElimLabels{17,16,78,96}, ElimValues{82,16,97,96};

constexpr Area SpeedDigits{26, 10, 73, 62}, SpeedUnit{76, 10, 92, 62};
constexpr Area TimerDigits{15, 30, 85, 81}, TimerLabel{35, 7, 67, 26};
constexpr Area ClockDigits{19, 17, 93, 60}, ClockDate{14, 66, 89, 85};
}
