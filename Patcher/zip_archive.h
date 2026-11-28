#pragma once
#include <string>
#include "miniz/miniz.h"

class ZipArchive
{
public:
	ZipArchive( std::string PatchPath );
	~ZipArchive();

public:
	mz_uint64 GetMaxFileSizeInZip( void );
	mz_uint64 ExtractFile( char *memBuf, mz_uint Num );

public:
	mz_uint64 max_file_size = 0;	// Самый большой файл в архиве. В не сжатом виде
	mz_uint max_files = 0;			// Число файлов в архиве
	bool zip_archive_init = false;	// Инициализация архива

private:
	mz_zip_archive zip_archive;	

};

// Чтение заголовков файлов и вывод на экран
// Будет использоваться для тестов
// @param (std::wstring) zipFilePath - Путь к архиву
// @param (uint32_t) DisParam - Параметр отображения
void ReadHeadFilesInZip( std::wstring zipFilePath, uint32_t DisParam );
