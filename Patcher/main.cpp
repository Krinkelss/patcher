#include <windows.h>
#include <locale.h>
#include <exception>
#include "SelectDialog.h"
#include <filesystem>
#include "Utils.h"
#include "base64_decode.h"
#include "md5.h"
#include "Options.h"
#include "Update.h"
#include "BinaryFormat.h"
#include "filewripper.h"
#include "CheckGameFile.h"
#include "BSDIFF.h"
#include "zip_archive.h"
#include "TmpFolder.h"

#pragma comment(lib, "version.lib" )
//#pragma warning(disable : 4996)

uint32_t AllFiles = 0;			// Всего файлов для обработки

uint32_t md5_check;				// Проверка эш файлов
uint32_t print_console;			// Вывод информации в консоль

// Объём памяти для работы с файлами
constexpr uint32_t mem_size = 10485760;	// 10 мегабайт

// Структура для хранения путей к файлам
struct WorkFile
{
	std::wstring PatchFile;		// Патч
	std::wstring OriginalFile;	// Оригинальный файл
	bool copyFile;				// Если true то скопировать файл
};

std::vector<WorkFile> WorkFileVector;

bool ApplyPatch_FRS( std::wstring GamePath, std::wstring TmpPath, std::wstring fPatch, char *memBuf, uint32_t memBufSize, DWORD MD5Check );
void FreeAllMem( char **memBuf );

/*#include <iostream>
#include <filesystem>

int main()
{
	setlocale( LC_ALL, "Russian" );

	std::string folder = "Z:\\eft_game";

	fs::path largestFile;
	std::uintmax_t largestSize = 0;

	for( const auto& entry : fs::recursive_directory_iterator( folder ) )
	{
		if( entry.is_regular_file() )
		{
			auto size = fs::file_size( entry );

			if( size > largestSize )
			{
				largestSize = size;
				largestFile = entry.path();
			}
		}
	}

	if( !largestFile.empty() )
	{
		double mb = largestSize / ( 1024.0 * 1024.0 );
		double gb = largestSize / ( 1024.0 * 1024.0 * 1024.0 );

		std::cout << "Самый большой файл: "	<< largestFile << '\n';

		std::cout << "Размер: "	<< largestSize << " байт\n";

		std::cout << std::fixed << std::setprecision( 2 );

		std::cout << "Размер: "	<< mb << " МБ\n";

		std::cout << "Размер: "	<< gb << " ГБ\n";
	}

	return 0;
}*/

int main( int argc, char* argv[] )
{	
	setlocale( LC_ALL, "Russian" );

	std::wstring version = GetAppVersion();

	wprintf( L"Patcher [%s]: Copyright (c) 2025 Krinkels [krinkels.org]\r\n", version.c_str() );
//////////////////////////////////////////////////////////////////////////
	/*try
	{
		checkfile();
	}
	catch( const std::runtime_error& e )
	{
		MessageBox( NULL, ( AnsiToUnicode( e.what() ) ).c_str(), L"checkfile:runtime_error", MB_OK | MB_ICONERROR );
		return 0; // Если не можем переименовать файл, то и пропатчить не сможем, нет смысла продолжать
	}
	return 0;*/
	//////////////////////////////////////////////////////////////////////////

	Options Opt;
	if( Opt.get_arguments( argc, argv ) == false )
		return 0;
				
	//------------------------------------------------------------------------------------------
	// Читаем идентификаторы, нужно для того чтоб посмотреть, вдруг разрабы ещё что то поменяли
	// И чтоб не портить клиент, сразу посмотрим что есть
	if( Opt.read_head_patch_file == PRINTHEAD_MIN || Opt.read_head_patch_file == PRINTHEAD_MAX || Opt.read_head_patch_file == PRINTHEAD_OTH )
	{
		SelectDialog sDialog;
		HRESULT hr = sDialog.PickFile( L"Выберите файл с патчем" );
		if( FAILED( hr ) )
		{
			wprintf( L"Файл не выбран, выходим\n" );
			return 0;
		}
		std::wstring PatchFile = sDialog.GetResult();	// Путь к файлу с патчем

		ReadHeadFilesInZip( PatchFile, Opt.read_head_patch_file );

		return 0;
	}
	//------------------------------------------------------------------------------------------

	if( Opt.check_update == UPDATE_ON )
	{
		try
		{
			if( CheckRelease( wstring_to_string( version ) ) == true )
				return 0;	// Обновились, можно выходить	
		}
		catch( ... )
		{
			MessageBox( nullptr, L"Неизвестная ошибка curl.\nДля отключения автоматической проверки новых версий\nзапустите программу с параметром \"-nocheck\"", L"Ошибка обновления", MB_ICONERROR );
		}
	}

	md5_check = Opt.md5_check;
	print_console = Opt.print_console;
	std::wstring GamePath;
	std::wstring PatchFile;

	// Проверяем переменную на наличие пути к игре
	if( Opt.InputGamePath.empty() == true ) // Строка пустая
	{
		//Выберем папку с игрой	
		SelectDialog sDialog;
		HRESULT hr = sDialog.PickFolder( L"Выберите папку с игрой" );
		if( FAILED( hr ) )
		{
			wprintf( L"Папка не выбрана, выходим\n" );
			return 0;
		}
		GamePath = sDialog.GetResult();	// Путь к папке с игрой
	}
	else
	{
		GamePath = string_to_wstring( Opt.InputGamePath );
	}

	// Теперь файл с патчем
	if( Opt.InputPatchPath.empty() == true ) // Строка пустая
	{
		SelectDialog sDialog;
		HRESULT hr = sDialog.PickFile( L"Выберите файл с патчем" );
		if( FAILED( hr ) )
		{
			wprintf( L"Файл не выбран, выходим\n" );
			return 0;
		}
		PatchFile = sDialog.GetResult();	// Путь к файлу с патчем
	}
	else
	{
		PatchFile = string_to_wstring( Opt.InputPatchPath );
	}

	// Проверим наличие EscapeFromTarkov.exe
	if( std::filesystem::exists( GamePath + L"\\EscapeFromTarkov.exe" ) == false )
	{
		std::wstring Tmp = L"Файл EscapeFromTarkov.exe не обнаружен по пути:\n" + GamePath;
		MessageBox( nullptr, Tmp.c_str(), L"Внимание", MB_ICONERROR );
		return 0;
	}

	//////////////////////////////////////////////////////////////
	// Проверим версию файла
	std::wstring versionexe = GetFileVersion( GamePath + L"\\EscapeFromTarkov.exe" );

	wprintf( L"Обнаружена версии Таркова: %s\n", versionexe.c_str() );

	std::wstring PatchFrom = ExtractVersion( std::filesystem::path( PatchFile ).filename().wstring() );

	if( versionexe != PatchFrom && Opt.chkData == false )
	{
		wprintf( L"Патч не подходит для этой версии игры" );
		return 0;
	}

	wprintf( L"Патч подходит для этой версии игры\n" );

/*	// НАчнём работать с архивом
	ZipArchive Patch( wstring_to_string( PatchFile ) );

	// Что то пошло не так, выходим
	if( Patch.zip_archive_init == false )
		return 0;
	
	// Самый большой файл, для выделения память
	mz_uint64 MaxFileSize = Patch.GetMaxFileSizeInZip();
	
	if( MaxFileSize == 0 )
	{
		wprintf( L"Размер файла равен нулю, что то пошло не так\n" );
		return 0;
	}

	// Выделим буфер размером с самый большой файл в архиве
	// Тогда, при работе, не нужно будет делать realloc
	char *memBuf = ( char * )VirtualAlloc( NULL, MaxFileSize + 1, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE );
	if( memBuf == NULL )
	{
		wprintf( L"Ошибка выделения памяти через VirtualAlloc. Errorcode: %d\n", GetLastError() );
		return 0;
	}

	for( mz_uint i = 0; i < Patch.max_files; ++i )
	{
		// Распакуем наш архив
		mz_uint64 UncompressSize = Patch.ExtractFile( memBuf, i );

		if( UncompressSize == 0 )
			return 0;


	}
	FreeAllMem( &memBuf );*/

	// Работа через временную папку
	//if( Opt.WorkInMemory == false )
	{		
		TmpFolder fTmp;

		// Инициализация временной папки. Или в заданной директории или в иситемной TEMP
		try
		{
			if( Opt.TempPath.empty() == true ) // Строка пустая
				fTmp.init();
			else
				fTmp.init( string_to_wstring( Opt.TempPath ) );
		}
		catch( const std::filesystem::filesystem_error &e )
		{
			MessageBox( NULL, string_to_wstring( e.what() ).c_str(), L"Ошибка при создании временной папки [filesystem_error]", MB_OK | MB_ICONERROR );
			return 0;
		}
		catch( const std::exception &e )
		{
			MessageBox( NULL, string_to_wstring( e.what() ).c_str(), L"Ошибка при создании временной папки [error_code]", MB_OK | MB_ICONERROR );
			return 0;
		}

		wprintf( L"Распаковываем патч\n" );
		if( ExtractZipArchive( PatchFile, fTmp.ReturnTempPath() ) == false )
			return 0;

		// Теперь найдём все файлы во временной папке
		std::vector<std::wstring> mPatchList = SearchAllFilesInDirectory( fTmp.ReturnTempPath() );

		if( mPatchList.size() == 0 )
		{
			wprintf( L"Странно, не найдено ни одного файла из распакованного патча. Дальнейшая работа невозможна\n" );
			return 0;
		}

		// Проверим файлы
		if( Opt.chkData == true )
		{
			uint32_t FRS = 0;
			uint32_t BSD = 0;
			uint32_t OTH = 0;

			struct OthF
			{
				std::string Head;
				uint32_t Num;
			};

			std::vector< OthF >OtherFile;

			constexpr size_t HEADER_SIZE = 8;
			char header[ HEADER_SIZE + 1 ] = { 0 };

			for( const auto& sData : mPatchList )
			{
				if( std::filesystem::path( sData ).extension().compare( L".patch" ) == 0 ) // То бишь расширение файла равно .patch, то что нужно
				{
					// Теперь нужно проверить идентификатор
					FILEWrapper Tmp( wstring_to_string( sData ).c_str(), false );

					Tmp.readfile( header, HEADER_SIZE, "Ошибка при чтении идентификатора в файле патча" );
					//Tmp.~FILEWrapper();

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

							OthF Tmp;
							Tmp.Num = OTH;
							Tmp.Head = header;
							OtherFile.emplace_back( Tmp );
						}
				}
			}

			wprintf( L"FRSNCDLT: %d\n", FRS );
			wprintf( L"BSDIFF40: %d\n", BSD );
			if( OtherFile.size() != 0 )
			{
				wprintf( L"\nЧто то другое\n" );
				for( const auto& sData : OtherFile )
				{
					printf( "[%d]: %s\n", sData.Num, sData.Head.c_str() );
				}
			}

			return 0;
		}

		// Выделим, в данном случае, 10 мегабайт. Для работы более чем хватит
		char *memBuf = ( char * )VirtualAlloc( NULL, mem_size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE );
		if( memBuf == NULL )
		{
			wprintf( L"Ошибка выделения памяти через VirtualAlloc. Errorcode: %d\n", GetLastError() );
			return 0;
		}

		AllFiles = mPatchList.size();
		wprintf( L"Будет обработано файлов: %d\n", AllFiles );

		uint32_t FilesProcessed = 1;	// Сколько файлов обработано
				
		// Приступим
		for( auto sData : mPatchList )
		{
			if( std::filesystem::path( sData ).extension().compare( L".patch" ) == 0 ) // То бишь расширение файла равно .patch
			{// Вот и файл патча
				try
				{
					// Получим относительный путь к файлу с патчем
					std::filesystem::path relativePath = std::filesystem::relative( sData, fTmp.ReturnTempPath() );

					// Оригинальный файл в папке с игрой
					std::filesystem::path OriginalFile = relativePath;
					OriginalFile.replace_extension();

					// Проверяем наличие оригинального файла
					// А то патч есть а файла может не быть
					if( std::filesystem::exists( wstring_to_string( GamePath + L"\\" + OriginalFile.wstring() ).c_str() ) == false )
					{
						wprintf( L"----------------------------------------------------\n" );
						wprintf( L"Файл не найден, пропускаем [%d/%d]: %s\n", FilesProcessed++, AllFiles, OriginalFile.wstring().c_str() );

						continue;
					}

					// Теперь нужно проверить идентификатор
					FILEWrapper Tmp( wstring_to_string( sData ).c_str(), false );

					constexpr size_t HEADER_SIZE = 8;
					char header[ HEADER_SIZE + 1 ] = { 0 };
					Tmp.readfile( header, HEADER_SIZE, "Ошибка при чтении идентификатора в файле патча" );
					Tmp.~FILEWrapper();
										
					wprintf( L"----------------------------------------------------\n" );
					wprintf( L"Обработка файла [%d/%d]: %s\n", FilesProcessed++, AllFiles, OriginalFile.wstring().c_str() );

					// В зависимости от, выбираем ту или иную функцию. Как бы ещё расширять не пришлось
					// В ApplyPatch_* всё равно дублируется проверка, т.к. тут она не совсем полная, а усреднённая
					if( memcmp( header, "FRSNCDLT", HEADER_SIZE ) == 0 )
					{
						ApplyPatch_FRS( GamePath, fTmp.ReturnTempPath(), sData, memBuf, mem_size, md5_check );
					}
					else
					if( memcmp( header, "BSDIFF40", HEADER_SIZE ) == 0 )
					{
						ApplyPatch_BSD( GamePath, fTmp.ReturnTempPath(), sData );
					}
					else
						throw std::runtime_error( "Неизвестный формат патча\n" + wstring_to_string( sData ) ); // Надеюсь не пригодится
				}
				catch( const std::runtime_error& e )
				{
					MessageBox( NULL, ( string_to_wstring( e.what() ) + L"\n" + sData ).c_str(), L"ApplyPatch:runtime_error", MB_OK | MB_ICONERROR );
					FreeAllMem( &memBuf );
					return 0; // Если не можем переименовать файл, то и пропатчить не сможем, нет смысла продолжать
				}
				catch( const std::bad_alloc& e )
				{
					MessageBox( NULL, ( string_to_wstring( e.what() ) + L"\n" + sData ).c_str(), L"ApplyPatch:bad_alloc", MB_OK | MB_ICONERROR );
					FreeAllMem( &memBuf );
					return 0; // Если не можем переименовать файл, то и пропатчить не сможем, нет смысла продолжать
				}

				// Теперь нужно скопировать файл в папку
				// Получим относительный путь к файлу с патчем
				std::wstring relativePath = std::filesystem::relative( sData, fTmp.ReturnTempPath() ).replace_extension();

				try
				{
					const std::filesystem::copy_options copyOptions = std::filesystem::copy_options::overwrite_existing;
					std::filesystem::copy( fTmp.ReturnTempPath() + L"\\123.tmp", GamePath + L"\\" + relativePath, copyOptions );
				}
				catch( const std::filesystem::filesystem_error& e )
				{
					MessageBox( NULL, ( string_to_wstring( e.what() ) + L"\n" + sData ).c_str(), L"Копирование файла [filesystem_error]", MB_OK | MB_ICONERROR );
					FreeAllMem( &memBuf );
					return 0; // Если не можем переименовать файл, то и пропатчить не сможем, нет смысла продолжать
				}
				catch( std::error_code& e )
				{
					MessageBox( NULL, ( string_to_wstring( e.message() ) + L"\n" + sData ).c_str(), L"Копирование файла [error_code]", MB_OK | MB_ICONERROR );
					FreeAllMem( &memBuf );
					return 0; // Если не можем переименовать файл, то и пропатчить не сможем, нет смысла продолжать
				}

				if( std::filesystem::remove( fTmp.ReturnTempPath() + L"\\123.tmp" ) == false )
				{
					MessageBox( nullptr, L"Не могу удалить файл 123.tmp", L"Внимание", MB_ICONERROR );
					FreeAllMem( &memBuf );
					return 0;
				}
			}
			else
			{// Просто файл, который нужно скопировать с заменой

				// Получим относительный путь к файлу с патчем
				std::wstring relativePath = std::filesystem::relative( sData, fTmp.ReturnTempPath() );

				try
				{
					std::filesystem::path FilePath = GamePath + L"\\" + relativePath;
					std::filesystem::create_directories( FilePath.parent_path() );
					std::filesystem::copy( sData, FilePath, std::filesystem::copy_options::overwrite_existing );
				}
				catch( const std::filesystem::filesystem_error& e )
				{
					if( MessageBox( nullptr, ( L"Ошибка копирования файла\n" + string_to_wstring( e.what() ) + L"\n\nПропустить?" ).c_str(), L"Копирование файла [filesystem_error]", MB_YESNO | MB_ICONERROR ) == IDYES )
					{
						continue;
					}
					else
					{
						FreeAllMem( &memBuf );
						return 0;
					}
				}
				catch( std::error_code& e )
				{
					if( MessageBox( nullptr, ( L"Ошибка копирования файла\n" + string_to_wstring( e.message() ) + L"\n\nПропустить?" ).c_str(), L"Копирование файла [error_code]", MB_YESNO | MB_ICONERROR ) == IDYES )
					{
						continue;
					}
					else
					{
						FreeAllMem( &memBuf );
						return 0;
					}
				}

				wprintf( L"----------------------------------------------------\n" );
				wprintf( L"Скопирован файл [%d/%d]: %s\n", FilesProcessed++, AllFiles, relativePath.c_str() );
			}
		}

		FreeAllMem( &memBuf );		
	}
	
	return 0;
}

void FreeAllMem( char **memBuf )
{
	VirtualFree( *memBuf, 0, MEM_RELEASE );
	*memBuf = nullptr;
}

// Функция патчинга файлов FRSNCDLTA
// @param (std::filesystem::path) GamePath - Путь к папке с игрой
// @param (std::filesystem::path) TmpPath - Путь к временной папке
// @param (std::filesystem::path) fPatch - Путь к файлу с патчем
// @param (char *) memBuf - Общий буфер для работы с файлами
// @param (uint32_t *) memBufSize - Размер выделенного буфера
// @param (DWORD) MD5Check - Проверка файлов MD5 хэш суммой. Не проверять, часть или все
bool ApplyPatch_FRS( std::wstring GamePath, std::wstring TmpPath, std::wstring fPatch, char *memBuf, uint32_t memBufSize, DWORD MD5Check )
{
	uint64_t start;
	uint64_t length;
	uint32_t ReadDataLength = 0;
	uint32_t b;
	size_t WriteData = 0, readData = 0;
	uint32_t progressPercentage = 0;
	uint32_t percent = 0;

	// Получим относительный путь к файлу с патчем
	std::filesystem::path relativePath = std::filesystem::relative( fPatch, TmpPath );

	// Оригинальный файл в папке с игрой
	std::filesystem::path OriginalFile = relativePath;
	OriginalFile.replace_extension();

	uint64_t filesize = std::filesystem::file_size( wstring_to_string( fPatch ).c_str() );

	// Так, теперь можно начать работать с файлами
	FILEWrapper PatchFile( wstring_to_string( fPatch ).c_str(), false );

	// Проверяем идентификатор файла, наш патч или не наш
	char header[ 10 ] = { 0 };
	PatchFile.readfile( header, 9, "Ошибка при чтении идентификатора в файле патча" );

	if( lstrcmpA( header, "FRSNCDLTA" ) != 0 )
	{
		throw std::runtime_error( "Неизвестный формат патча" );
	}

	// Теперь проверим версию
	//PatchFile.readfile( TmpBuf, 1, "Ошибка при чтении версии в файле патча" );
	uint32_t version = PatchFile.getint( "Ошибка при чтении версии в файле патча" );

	if( version != 1 ) // Версия должна быть равна 1
		throw std::runtime_error( "Некорректный байт версии" );

	// Читаем длину json строки
	// Спасибо Shegorat за наводку
	uint32_t jsonLength = PatchFile.read_7bit_encoded_int();

	// По идее такого не может быть, но чем чёрт не шутит
	if( jsonLength > 256 )
		throw std::runtime_error( "Размер json строки больше чем буфер" );

	// Читаем саму строку
	char metadataStr[ 256 ];
	PatchFile.readfile( metadataStr, jsonLength, "Ошибка при чтении json строки в файле патча" );
	metadataStr[ jsonLength ] = '\0';

	std::unordered_map<std::string, std::string> parsedJson = ParseJson( metadataStr );

	// Данные патченного файла
	expectedFileHashAlgorithm = parsedJson[ "expectedFileHashAlgorithm" ];	// MD5 или другой алгоритм
	expectedFileHash = parsedJson[ "expectedFileHash" ];						// Строка в base64

	// Данные оригинального файла
//	PatchFile.baseFileHashAlgorithm = parsedJson[ "baseFileHashAlgorithm" ];			// MD5 или другой алгоритм
//	PatchFile.baseFileHash = parsedJson[ "baseFileHash" ];								// Строка в base64

	if( expectedFileHashAlgorithm != "MD5" )
		MD5Check = MD5_OFF;	// В json массиве задан какой то другой алгорит хэширования, значит, в дальнейшем, с MD5 работать не будем

	FILEWrapper FileBeforeFix( wstring_to_string( GamePath + L"\\" + OriginalFile.wstring() ).c_str(), false );
	FILEWrapper FileAfterFix( wstring_to_string( TmpPath + L"\\123.tmp" ).c_str(), true );

	CMd5 md5Context;

	if( MD5Check == MD5_ALL || MD5Check == MD5_ACS )
		Md5_Init( &md5Context );

	while( ( b = PatchFile.getint( "Ошибка чтения служебного байта" ) ) > 0 )
	{
		if( b == CopyCommand )
		{
			PatchFile.readfile( &start, sizeof( start ), "Ошибка чтения смещения начала для копирования" );
			PatchFile.readfile( &length, sizeof( length ), "Ошибка чтения размера копируемого участка" );

			// Устанавливаем смещение в оригинальном файле
			// Чтоб от туда прочитать данные размером "length"
			FileBeforeFix.fseekfile( start, "Ошибка при установке смещения в оригинальном файле" );

			while( length != 0 )
			{
				// Выбираем минимум. При использовании малого количества памяти memBufSize будет меньше чем length. Но не всегда
				ReadDataLength = min( memBufSize, length );

				// Читаем данные
				readData = FileBeforeFix.readfile( memBuf, ReadDataLength, "Ошибка при чтении оригинального файла" );

				if( MD5Check == MD5_ALL || MD5Check == MD5_ACS )
					Md5_Update( &md5Context, ( unsigned char * )memBuf, readData );

				// Пишем в файл
				FileAfterFix.writefile( memBuf, ReadDataLength, "Ошибка при записи в патченный файл" );

				length -= ReadDataLength;
			}
		}
		else
			if( b == DataCommand )
			{
				PatchFile.readfile( &length, sizeof( length ), "Ошибка чтения размера блока для копирования" );

				while( length != 0 )
				{
					// Выбираем минимум. При использовании малого количества памяти memBufSize будет меньше чем length. Но не всегда
					ReadDataLength = min( memBufSize, length );

					PatchFile.readfile( memBuf, ReadDataLength, "Ошибка чтения блока для копирования" );

					if( MD5Check == MD5_ALL || MD5Check == MD5_ACS )
						Md5_Update( &md5Context, ( unsigned char * )memBuf, ReadDataLength );

					// Пишем в файл
					FileAfterFix.writefile( memBuf, ReadDataLength, "Ошибка при записи в патченный файл" );

					length -= ReadDataLength;
				}
			}
			else
			{
				throw std::runtime_error( "Неизвестный байт" );
			}


		percent = SetFilePointer( PatchFile.get(), NULL, NULL, FILE_CURRENT ) * 100 / filesize;


		if( progressPercentage < percent && print_console == PRINT_CONSOLE_MAX )
		{
			progressPercentage = percent;
			wprintf( L"\r%d%%", percent );
		}
	}

	if( MD5Check == MD5_ALL || MD5Check == MD5_ACS )
	{
		unsigned char md5Digest[ 16 ]; // MD5-хэш состоит из 16 байт
		Md5_Final( &md5Context, md5Digest );

		std::string expectedFH = base64_decode( expectedFileHash );
		std::string digesthash = binToHex( ( char * )md5Digest, 16 );


		if( expectedFH != digesthash )
		{
			throw std::runtime_error( "Хэш файла " + std::filesystem::path( fPatch ).filename().string() + " и хэш в файле патча не совпадают\nДальнейшая работа невозможна" );
		}

		if( print_console == PRINT_CONSOLE_MAX )
		{
			wprintf( L"\r100%%\n" );

			// Выводим MD5-хэш в виде шестнадцатеричной строки
			wprintf( L"MD5-хэш файла: " );
			for( int i = 0; i < 16; i++ )
			{
				printf( "%02x", md5Digest[ i ] );
			}
			wprintf( L"\nХэш файла и хэш из патча совпадают\n" );
		}
	}

	return true;
}