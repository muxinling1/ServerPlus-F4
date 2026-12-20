#pragma once
#include <chrono>
#include <cstdint>

// Visual timelines use unsigned elapsed milliseconds. A producer and all its
// consumers must use this same clock, never a GetTickCount deadline.
inline std::uint32_t SkeetoAnimationMs() {
	using namespace std::chrono;
	return static_cast<std::uint32_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

// Short event notices share a 100 ms entrance and a 450 ms exit.
inline int SkeetoNoticeAlpha(std::uint32_t elapsed, std::uint32_t duration) {
	if (elapsed >= duration) return 0;
	if (elapsed < 100u) return int(elapsed * 255 / 100);
	const auto left = duration - elapsed;
	return left < 450u ? int(left * 255 / 450) : 255;
}
