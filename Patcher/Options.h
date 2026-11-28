#pragma once
#include <windows.h>
#include <vector>
#include <filesystem>

constexpr uint32_t MD5_OFF = 0;				// Выкл
constexpr uint32_t MD5_ALL = 1;				// Проверка всех файлов
constexpr uint32_t MD5_ACS = 2;				// Проверить только Assembly-CSharp.dll

constexpr uint32_t PRINT_CONSOLE_MIN = 0;	// Выводить основную информацию в консоль
constexpr uint32_t PRINT_CONSOLE_MAX = 1;	// Выводить всю информацию в консоль

constexpr uint32_t UPDATE_OFF = 0;			// Выключить проверку обновления
constexpr uint32_t UPDATE_ON = 1;			// Включить проверку обновления

// Проверка целостности файлов после обновление
constexpr uint32_t INTEGRITY_CHECK_OFF = 0;	// Выкл
constexpr uint32_t INTEGRITY_CHECK_ON = 1;	// Проверять только хэш
constexpr uint32_t INTEGRITY_CHECK_ALL = 2;	// Проверять хэш и размер файла

// Чтение идентификатора файла
constexpr uint32_t PRINTHEAD_MIN = 0;	// Только результат
constexpr uint32_t PRINTHEAD_MAX = 1;	// Заголовок + имя файла
constexpr uint32_t PRINTHEAD_OTH = 2;	// Заголовок + имя файла, только для неизвестных


class Options
{
public:
	Options() = default;
	~Options() = default;

	bool get_arguments( int argc, char* argv[] )
	{
		/*std::vector<std::string> args = std::vector<std::string>();
		for( int i = 1; i < argc; i++ )
			args.emplace_back( argv[ i ] );*/
		std::vector<std::string> args( argv + 1, argv + argc );

		return parse_arguments( args );
	}


private:
	bool parse_arguments( const std::vector<std::string>& args )
	{
		for( int i = 0; i < args.size(); ++i )
		{
			if( args[ i ] == "-h" || args[ i ] == "-help" )
			{
				PrintHelp();
				return false;
			}

			if( args[ i ] == "-hash0" )
				md5_check = MD5_OFF;
			else
				if( args[ i ] == "-hash1" )
					md5_check = MD5_ALL;
				else
					if( args[ i ] == "-v" )
						print_console = PRINT_CONSOLE_MAX;
					else
						if( args[ i ] == "-nocheck" )
							check_update = UPDATE_OFF;
						else
							if( args[ i ] == "-ic1" )
								integrity_check = INTEGRITY_CHECK_ON;
							else
								if( args[ i ] == "-ic2" )
									integrity_check = INTEGRITY_CHECK_ALL;
								else
									if( args[ i ] == "-rhp1" )
										read_head_patch_file = PRINTHEAD_MIN;
									else
										if( args[ i ] == "-rhp2" )
											read_head_patch_file = PRINTHEAD_MAX;
										else
											if( args[ i ] == "-rhp3" )
												read_head_patch_file = PRINTHEAD_OTH;
											else
												if( args[ i ] == "-game" )
													InputGamePath = args[ ++i ];
												else
													if( args[ i ] == "-patch" )
														InputPatchPath = args[ ++i ];
													else
														if( args[ i ] == "-temp" )
															TempPath = args[ ++i ];
														else
															/*if( args[ i ] == "-wim" )
																WorkInMemory = true;
															else*/
																if( args[ i ] == "-chkdata" )	// Служебная команда
																	chkData = true;
																else
																	wprintf( L"Неизвестный аргумент: %s\n", string_to_wstring( args[ i ] ).c_str() );
		}

		return true;
	}

	void PrintHelp()
	{
		// Дизайн консоли: Skymmer
		wprintf( L"Как пользоваться: \"Patcher.exe\" <опции>\n" );
		wprintf( L"\n" );
		wprintf( L"Опции:\n" );
		wprintf( L" -h, -help	Вывод справки\n" );
		wprintf( L" -game <path>	Путь к папке с игрой\n" );
		wprintf( L" -patch <path>	Путь к файлу с патчем\n" );
		wprintf( L" -temp <path>	Задать путь к верменной папке\n" );
		//wprintf( L" -wim	Работа с патчем осуществляется в памяти, без использования физического насителя\n" );
		//wprintf( L"		При использовании игнорируется параметр \"- temp\"\n" );
		wprintf( L" -hash{0|1}	Проверять хэши пропатченных файлов после обработки.\n" );
		wprintf( L"		0 - Не проверять файлы, 1 - Проверять все файлы\n" );
		wprintf( L"		По умолчанию включена проверка только Assembly-CSharp.dll\n" );
		wprintf( L" -v		Вывод в консоль расширенной информации\n" );
		wprintf( L" -nocheck	Отключить автоматическую проверку новых версий\n" );
		/*wprintf( L" -ic{1|2}	Проверять целостность файлов игры после применения патча\n" );
		wprintf( L"		1 - Проверять только хэш, 2 - проверять хэш и размер файла\n" );
		wprintf( L"		По умолчанию выключено\n" );*/
		wprintf( L"\n" );
		wprintf( L"Пример: Patcher.exe -hash1 -v -nocheck -game \"C:\\EFT\" -patch \"C:\\Client.update\"\n" );

	}

public:
	uint32_t md5_check = MD5_ACS;					// По умолчанию будет проверка только Assembly-CSharp.dll
	uint32_t print_console = PRINT_CONSOLE_MIN;		// Вывод информации в консоль. По умолчанию минимальная
	uint32_t check_update = UPDATE_ON;				// Проверка наличия обновления 
	uint32_t integrity_check = INTEGRITY_CHECK_OFF;	// Проверка целостности файлов после обновление
	uint32_t read_head_patch_file = -1;				// Чтение идентификатора файла
//	bool WorkInMemory = false;						// Архив распаковывается в память, 123.tmp там же. 
	bool chkData = false;							// Проверка заголовка файлов

public:
	// Пути, путь к игре и путь к патчу
	std::string InputGamePath;
	std::string InputPatchPath;
	std::string TempPath;
};