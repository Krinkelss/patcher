#include <filesystem>
#include "zip_archive.h"
#include "Utils.h"

ZipArchive::ZipArchive( std::string PatchPath )
{
	memset( &zip_archive, 0, sizeof( zip_archive ) );

	// Инициализация архива
	if( mz_zip_reader_init_file( &zip_archive, PatchPath.c_str(), 0 ) == MZ_FALSE )
	{
		//printf( "Не удалось открыть файл: %s\n", PatchPath.c_str() );
		const mz_zip_error err = mz_zip_get_last_error( &zip_archive );
		printf( "Не удалось открыть файл: %s\n", PatchPath.c_str() );
		printf( "[ZipArchive] miniz error: %s (%d)\n", mz_zip_get_error_string( err ), ( int )err );
		return;
	}

	zip_archive_init = true;

	// Сразу узнаем сколько файлов в архиве
	max_files = mz_zip_reader_get_num_files( &zip_archive );
}

ZipArchive::~ZipArchive()
{
	mz_zip_reader_end( &zip_archive );
}

// Функция для поиска самого большого файла в архиве в несжатом виде
// @return (mz_uint64) - Размер файла
mz_uint64 ZipArchive::GetMaxFileSizeInZip( void )
{
	// Архив не открыт
	if( zip_archive_init == false )
		return 0;

	// Пробежимся и найдём самый большой файл
	for( mz_uint i = 0; i < max_files; ++i )
	{
		mz_zip_archive_file_stat stat;

		if( mz_zip_reader_file_stat( &zip_archive, i, &stat ) == MZ_FALSE )
		{
			const mz_zip_error err = mz_zip_get_last_error( &zip_archive );
			wprintf( L"Не удалось получить информацию о файле\n" );
			printf( "[GetMaxFileSizeInZip] miniz error: %s (%d)\n", mz_zip_get_error_string( err ), ( int )err );
			continue;
		}

		if( stat.m_uncomp_size > max_file_size )
		{
			max_file_size = stat.m_uncomp_size;
		}
	}

	return max_file_size;
}

// Распаковка файла в память
// Архив должен быть открыт
// @param (char *) memBuf - Буфер, куда будет распакован файл
// @param (mz_uint) Num - Номер файла в архиве, для распаковки
// @return (uint32_t) - Размер распакованного файла
mz_uint64 ZipArchive::ExtractFile( char *memBuf, mz_uint Num )
{
	mz_zip_archive_file_stat stat;

	if( mz_zip_reader_file_stat( &zip_archive, Num, &stat ) == MZ_FALSE )
	{
		const mz_zip_error err = mz_zip_get_last_error( &zip_archive );
		printf( "[ExtractFile] miniz error: %s (%d)\n", mz_zip_get_error_string( err ), ( int )err );

		return 0;
	}

	if( mz_zip_reader_extract_to_mem( &zip_archive, Num, memBuf, stat.m_uncomp_size, 0 ) == MZ_FALSE )
	{
		const mz_zip_error err = mz_zip_get_last_error( &zip_archive );
		printf( "[ExtractFile] miniz error: %s (%d)\n", mz_zip_get_error_string( err ), ( int )err );

		return 0;
	}


	return stat.m_uncomp_size;
}


// Чтение заголовков файлов и вывод на экран
// Будет использоваться для тестов
// @param (std::wstring) zipFilePath - Путь к архиву
// @param (uint32_t) DisParam - Параметр отображения
void ReadHeadFilesInZip( std::wstring zipFilePath, uint32_t DisParam )
{
	mz_zip_archive zip_archive;
	memset( &zip_archive, 0, sizeof( zip_archive ) );

	std::string zipFilePathA = wstring_to_string( zipFilePath );

	wprintf( L"Инициализация архива\n" );

	// Инициализация архива
	if( mz_zip_reader_init_file( &zip_archive, zipFilePathA.c_str(), 0 ) == MZ_FALSE )
	{
		const mz_zip_error err = mz_zip_get_last_error( &zip_archive );
		printf( "Не удалось открыть файл: %s\n", zipFilePathA.c_str() );
		printf( "miniz error: %s (%d)\n", mz_zip_get_error_string( err ), ( int )err );
		return;
	}

	mz_uint num_files = mz_zip_reader_get_num_files( &zip_archive );
	wprintf( L"Файлов в архиве %d\n", num_files );

	constexpr size_t HEADER_SIZE = 8;
	char header[ HEADER_SIZE + 1 ] = { 0 };
	size_t total = 0;
	mz_zip_archive_file_stat file_stat;
	int FRS = 0;
	int BSD = 0;
	int OTH = 0;
	int Simple_File = 0;

	size_t want;
	size_t n;

	for( mz_uint i = 0; i < num_files; ++i )
	{
		if( mz_zip_reader_file_stat( &zip_archive, i, &file_stat ) == MZ_FALSE )
		{
			const mz_zip_error err = mz_zip_get_last_error( &zip_archive );
			wprintf( L"Не удалось получить информацию о файле\n" );
			printf( "miniz error: %s (%d)\n", mz_zip_get_error_string( err ), ( int )err );
			mz_zip_reader_end( &zip_archive );
			return;
		}

		// Пропускаем директории
		if( mz_zip_reader_is_file_a_directory( &zip_archive, i ) == MZ_TRUE )
			continue;

		if( std::filesystem::path( file_stat.m_filename ).extension().compare( ".patch" ) != 0 ) // То бишь расширение файла не .patch, пропускаем
		{
			++Simple_File;
			continue;
		}

		mz_zip_reader_extract_iter_state *iter = mz_zip_reader_extract_iter_new( &zip_archive, i, 0 );
		if( !iter )
		{
			printf( "Ошибка итерации\n" );
			const mz_zip_error err = mz_zip_get_last_error( &zip_archive );
			printf( "miniz error: %s (%d)\n", mz_zip_get_error_string( err ), ( int )err );
			mz_zip_reader_end( &zip_archive );
			return;
		}

		memset( header, 0, sizeof( header ) );
		total = 0;
		while( total < HEADER_SIZE )
		{
			/*size_t want = sizeof( header );

			if( want > READ_SIZE - total )
				want = READ_SIZE - total;*/

			want = HEADER_SIZE - total;

			n = mz_zip_reader_extract_iter_read( iter, header + total, want );

			if( n == 0 )
				break;

			total += n;
		}

		mz_zip_reader_extract_iter_free( iter );

		if( DisParam == 0 ) // Только результат
		{
			if( memcmp( header, "FRSNCDLT", HEADER_SIZE ) == 0 )
			{
				++FRS;
			}
			else
				if( memcmp( header, "BSDIFF40", HEADER_SIZE ) == 0 )
				{
					++BSD;
				}
				else
				{
					++OTH;
				}
		}
		else
			if( DisParam == 1 ) // Заголовок + имя файла
			{
				wprintf( L"----------------------------------------------------\n" );

				if( memcmp( header, "FRSNCDLT", HEADER_SIZE ) == 0 )
				{
					printf( "Файл: %s\nИдентификатор: %s\n", file_stat.m_filename, header );
					++FRS;
				}
				else
					if( memcmp( header, "BSDIFF40", HEADER_SIZE ) == 0 )
					{
						printf( "Файл: %s\nИдентификатор: %s\n", file_stat.m_filename, header );
						++BSD;
					}
					else
					{
						printf( "Неизвестный формат патча\n%s\n%s\n", file_stat.m_filename, header );
						++OTH;
					}
			}
			else
				if( DisParam == 2 ) // Заголовок + имя файла, только для неизвестных
				{
					if( memcmp( header, "FRSNCDLT", HEADER_SIZE ) == 0 )
					{
						++FRS;
					}
					else
						if( memcmp( header, "BSDIFF40", HEADER_SIZE ) == 0 )
						{
							++BSD;
						}
						else
						{
							++OTH;
							printf( "Неизвестный формат патча\n%s\n%s\n", file_stat.m_filename, header );
						}
				}
	}

	// Завершение работы с архивом
	mz_zip_reader_end( &zip_archive );

	wprintf( L"----------------------------------------------------\n" );
	wprintf( L"FRSNCDLT: %d\nBSDIFF40: %d\nНеизвестных: %d\nПростых файлов: %d\n", FRS, BSD, OTH, Simple_File );

	return;
}