/*
	Copyright 2012 bitHeads inc.

	This file is part of the BaboViolent 2 source code.

	The BaboViolent 2 source code is free software: you can redistribute it and/or 
	modify it under the terms of the GNU General Public License as published by the 
	Free Software Foundation, either version 3 of the License, or (at your option) 
	any later version.

	The BaboViolent 2 source code is distributed in the hope that it will be useful, 
	but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or 
	FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

	You should have received a copy of the GNU General Public License along with the 
	BaboViolent 2 source code. If not, see http://www.gnu.org/licenses/.
*/

#include "MemIO.h"



//
// Constructeur
//
MemIO::MemIO(unsigned int size): m_pos(0), m_size(size), m_end(0)
{
	m_data = new char[m_size];
}



//
// Destructeur
//
MemIO::~MemIO()
{
	delete[] m_data;
}



//
// Not implemented for MemIO
//
void MemIO::putLine(CString line) {}
CString MemIO::getLine() { return ""; }



// Copies the next n bytes; past the end of the last write (a short or hostile map download) they read as zero (R5)
void MemIO::read(void * dst, size_t n)
{
	size_t left = m_pos < m_end ? m_end - m_pos : 0;
	size_t got = n < left ? n : left;
	if (got) memcpy(dst, m_data + m_pos, got);
	memset(static_cast<char *>(dst) + got, 0, n - got);
	m_pos += (unsigned int)n;
}


//
// Les puts, pour �crire en binaire dans le fichier
//
void MemIO::put(bool data) {}

void MemIO::put(char data) {}

void MemIO::put(char * data, int size)
{
	// Expand by 50% if limit reached (at least to fit this write)
	if(m_pos + size > m_size) {
		unsigned int newsize = m_size+m_size/2;
		if (newsize < m_pos + size) newsize = m_pos + size;
		char* tmp = new char[newsize];
		memcpy(tmp, m_data, m_size);
		delete[] m_data;
		m_data = tmp;
		m_size = newsize;

	}
	memcpy(m_data+m_pos,data,size);
	m_pos += size;
	m_end = m_pos; // writes are sequential: the last one ends the data
}

void MemIO::put(unsigned char data) {}

void MemIO::put(unsigned char * data, int size) {}

void MemIO::put(int data) {}

void MemIO::put(unsigned int data) {}

void MemIO::put(long data) {}

void MemIO::put(long * data, int size) {}

void MemIO::put(unsigned long data) {}

void MemIO::put(unsigned long * data, int size) {}

void MemIO::put(float data) {}

void MemIO::put(float * data, int size) {}

void MemIO::put(double data) {}

void MemIO::put(double * data, int size) {}

void MemIO::put(CString data) {}

void MemIO::putFixedString(CString data) {}

void MemIO::put(CVector3f data) {}

void MemIO::put(CVector4f data) {}

