// A game's own random numbers (ROBO-012, ADR ROBO-012): the rules draw from Game::random, never from rand(), so a match
// with the same seed and the same inputs plays the same way. Client-only effects keep rand().
#pragma once
#include <cstdint>
#include <random>

class Random
{
public:
	void seed(uint32_t value) { engine.seed(value); }
	// 0 to n - 1, n > 0
	int below(int n) { return (int)(engine() % (uint32_t)n); }
	// from (included) to `to` (left out)
	float between(float from, float to) { return from + (to - from) * (float)(engine() / 4294967296.0); }

private:
	std::mt19937 engine{std::random_device{}()}; // the standard fixes its sequence, so it is the same on every platform
};
