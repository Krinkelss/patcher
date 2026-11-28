#pragma once
#include <windows.h>
#include <stdint.h>

class FILEWrapper
{
public:
	FILEWrapper( const char *filePath, bool writeAccess );
	~FILEWrapper();

public:
	DWORD readfile( void *buffer, uint32_t ReadLen, const char *ErrorText );
	void writefile( void *buffer, uint32_t WriteLen, const char *ErrorText );
	// Функция для чтения 7-битного сжатого целого числа
	uint32_t read_7bit_encoded_int( void );
	uint32_t getint( const char *ErrorText );
	void fseekfile( uint32_t offset, const char *ErrorText );
	HANDLE get( void );

private:
	HANDLE hFile;
};

//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////

class MemoryFile
{
private:
	const char* m_data = nullptr;
	size_t m_size = 0;
	size_t m_pos = 0;

public:
	MemoryFile( const char* data, size_t size ) : m_data( data ), m_size( size )
	{}

	size_t Read( void* buffer, size_t readLen, const char* errorText )
	{
		if( m_pos + readLen > m_size )
			throw std::runtime_error( errorText );

		memcpy( buffer, m_data + m_pos, readLen );

		m_pos += readLen;

		return readLen;
	}

	void Seek( size_t pos )
	{
		if( pos > m_size )
			throw std::runtime_error( "Invalid seek position" );

		m_pos = pos;
	}
};