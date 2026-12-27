// Field-by-field little-endian encoding for messages added since ROBO-137, so a compiler's struct layout never reaches
// the wire. Each such message has a writeFields and a readFields below; PacketCheck.cpp checks its size first.
#pragma once
#include "netPacket.h"

#include <vector>

namespace packet
{
	template <typename T>
	void putField(std::vector<char>& out, T value)
	{
		for (size_t i = 0; i < sizeof(T); ++i)
			out.push_back((char)((uint32_t)value >> (8 * i)));
	}
	template <typename T>
	void getField(const char*& in, T& value)
	{
		uint32_t bits = 0;
		for (size_t i = 0; i < sizeof(T); ++i)
			bits |= (uint32_t)(uint8_t)*in++ << (8 * i);
		value = (T)bits;
	}

	inline std::vector<char> writeFields(const net_clsv_capabilities& m)
	{
		std::vector<char> out;
		putField(out, m.capabilities);
		return out;
	}
	inline void readFields(const char* in, net_clsv_capabilities& m)
	{
		getField(in, m.capabilities);
	}

	inline std::vector<char> writeFields(const net_svcl_position_correction& m)
	{
		std::vector<char> out;
		putField(out, m.position[0]);
		putField(out, m.position[1]);
		return out;
	}
	inline void readFields(const char* in, net_svcl_position_correction& m)
	{
		getField(in, m.position[0]);
		getField(in, m.position[1]);
	}
}
