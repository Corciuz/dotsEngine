#pragma once
#include <chrono>
#include <unordered_map>
#include <string>

class Profiler
{
public:
	static std::unordered_map<std::string, float> timings;

	static void Set(const std::string& label, float ms)
	{
		timings[label] = ms;
	}
};

class ScopedTimer
{
public:
	ScopedTimer(const std::string& label) : name(label)
	{
		start = std::chrono::high_resolution_clock::now();
	}
	~ScopedTimer()
	{
		auto end = std::chrono::high_resolution_clock::now();
		float ms = std::chrono::duration<float, std::milli>(end - start).count();
		Profiler::Set(name, ms);
	}
private:
	std::string name;
	std::chrono::high_resolution_clock::time_point start;
};