#include "ControlWindow.hpp"

#ifdef _WIN32

#include "CanAdapters.hpp"

#include <fstream>

int ControlWindow::run()
{
	// The settings and the object pool are next to the program
	char path[MAX_PATH] = {};
	GetModuleFileNameA(nullptr, path, MAX_PATH);
	SetCurrentDirectoryA(std::string(path).substr(0, std::string(path).find_last_of('\\')).c_str());
	FreeConsole();

	WNDCLASSA type = {};
	type.lpfnWndProc = on_message;
	type.hInstance = GetModuleHandleA(nullptr);
	type.hCursor = LoadCursor(nullptr, IDC_ARROW);
	type.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
	type.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
	type.lpszClassName = "AgIsoWolfenstein";
	RegisterClassA(&type);

	NONCLIENTMETRICSA metrics = {};
	metrics.cbSize = sizeof(metrics);
	SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0);
	font = CreateFontIndirectA(&metrics.lfMessageFont);

	const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
	RECT area = { 0, 0, scale(460), scale(350) };
	AdjustWindowRect(&area, style, FALSE);
	window = CreateWindowExA(WS_EX_CONTROLPARENT, type.lpszClassName, "AgIsoWolfenstein " GAME_VERSION, style, CW_USEDEFAULT, CW_USEDEFAULT, area.right - area.left, area.bottom - area.top, nullptr, nullptr, type.hInstance, nullptr);
	if (nullptr == window)
	{
		return 1;
	}
	SetWindowLongPtrA(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
	create_controls();
	load_settings();
	show_state("Stopped");
	ShowWindow(window, SW_SHOWDEFAULT);
	SetTimer(window, 1, TIMER_MS, nullptr);
	if (BST_CHECKED == IsDlgButtonChecked(window, AutoStartBox))
	{
		start_game();
	}

	MSG message = {};
	while (GetMessageA(&message, nullptr, 0, 0) > 0)
	{
		if (!send_key(message) && !IsDialogMessageA(window, &message))
		{
			TranslateMessage(&message);
			DispatchMessageA(&message);
		}
	}
	DeleteObject(font);
	return 0;
}

std::string ControlWindow::read_keys()
{
	const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
	char keys[64];
	DWORD length = 0;

	if (!PeekNamedPipe(input, nullptr, 0, nullptr, &length, nullptr) || (0 == length) || !ReadFile(input, keys, sizeof(keys), &length, nullptr))
	{
		length = 0;
	}
	return std::string(keys, length);
}

bool ControlWindow::is_stop_requested()
{
	return !PeekNamedPipe(GetStdHandle(STD_INPUT_HANDLE), nullptr, 0, nullptr, nullptr, nullptr);
}

LRESULT CALLBACK ControlWindow::on_message(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	auto *self = reinterpret_cast<ControlWindow *>(GetWindowLongPtrA(window, GWLP_USERDATA));

	if (nullptr != self)
	{
		switch (message)
		{
			case WM_COMMAND:
				self->on_command(LOWORD(wParam), HIWORD(wParam));
				return 0;
			case WM_TIMER:
				self->on_timer();
				return 0;
			case WM_ACTIVATE:
				if (WA_INACTIVE == LOWORD(wParam))
				{
					self->release_keys();
				}
				break;
			case WM_CLOSE:
				self->save_settings();
				self->stop_game();
				if (nullptr != self->process)
				{
					WaitForSingleObject(self->process, STOP_TIME_MS);
					self->close_game();
				}
				DestroyWindow(window);
				return 0;
			case WM_DESTROY:
				PostQuitMessage(0);
				return 0;
			default:
				break;
		}
	}
	return DefWindowProcA(window, message, wParam, lParam);
}

int ControlWindow::scale(int pixels) const
{
	return MulDiv(pixels, static_cast<int>(GetDpiForSystem()), 96);
}

HWND ControlWindow::add_control(const char *type, const char *text, DWORD style, int x, int y, int width, int height, int id)
{
	const HWND control = CreateWindowExA(0, type, text, WS_CHILD | WS_VISIBLE | style, scale(x), scale(y), scale(width), scale(height), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr, nullptr);
	SendMessageA(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
	return control;
}

void ControlWindow::create_controls()
{
	add_control("STATIC", "CAN adapter", 0, 12, 15, 90, 20, -1);
	const HWND list = add_control("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 105, 12, 343, 300, AdapterList);
	for (const auto &adapter : CanAdapters::get_all())
	{
		const std::string name = std::string(adapter.name) + (CanAdapters::is_library_missing(adapter.library) ? " (driver not installed)" : "");
		SendMessageA(list, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
	}
	add_control("STATIC", "Address", 0, 12, 47, 90, 20, -1);
	add_control("EDIT", "", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 105, 44, 343, 23, InterfaceEdit);
	add_control("BUTTON", "Start automatically when this window opens", BS_AUTOCHECKBOX | WS_TABSTOP, 105, 74, 343, 22, AutoStartBox);
	add_control("BUTTON", "Start", BS_DEFPUSHBUTTON | WS_TABSTOP, 105, 104, 90, 28, StartButton);
	add_control("BUTTON", "Stop", WS_TABSTOP, 203, 104, 90, 28, StopButton);
	add_control("STATIC", "", SS_ENDELLIPSIS, 303, 110, 145, 20, StatusText);
	add_control("EDIT", "", WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, 12, 166, 436, 172, LogText);
	add_control("STATIC", "While this window is active: arrows or WASD to move, Space to shoot", 0, 12, 142, 436, 20, KeysText);
}

void ControlWindow::on_command(int id, int notification)
{
	if ((AdapterList == id) && (CBN_SELCHANGE == notification))
	{
		SetDlgItemTextA(window, InterfaceEdit, CanAdapters::get_default_interface(get_driver()));
	}
	else if (((StartButton == id) || (IDOK == id)) && (nullptr == process))
	{
		start_game();
	}
	else if (StopButton == id)
	{
		stop_game();
	}
}

void ControlWindow::on_timer()
{
	if (nullptr == process)
	{
		return;
	}
	read_log();

	DWORD exitCode = 0;
	if (WAIT_OBJECT_0 == WaitForSingleObject(process, 0))
	{
		GetExitCodeProcess(process, &exitCode);
		read_log();
		close_game();
		show_state((0 == exitCode) ? "Stopped" : "Stopped, see below");
	}
	else if ((0 != stopTime_ms) && ((GetTickCount64() - stopTime_ms) > STOP_TIME_MS))
	{
		close_game();
		show_state("Stopped");
	}
}

char ControlWindow::get_key(WPARAM virtualKey)
{
	switch (virtualKey)
	{
		case VK_UP:
		case 'W':
			return 'W';
		case VK_DOWN:
		case 'S':
			return 'S';
		case VK_LEFT:
		case 'A':
			return 'A';
		case VK_RIGHT:
		case 'D':
			return 'D';
		case VK_SPACE:
			return 'F';
		default:
			return 0;
	}
}

bool ControlWindow::send_key(const MSG &message)
{
	constexpr LPARAM WAS_DOWN = 1 << 30;
	const bool isPressed = WM_KEYDOWN == message.message;
	const char key = (isPressed || (WM_KEYUP == message.message)) ? get_key(message.wParam) : 0;

	if ((0 == key) || (nullptr == keyPipe))
	{
		return false;
	}
	if (!isPressed || (0 == (message.lParam & WAS_DOWN)))
	{
		const char data = isPressed ? key : static_cast<char>(key + ('a' - 'A'));
		DWORD written = 0;
		WriteFile(keyPipe, &data, 1, &written, nullptr);
	}
	return true;
}

void ControlWindow::release_keys()
{
	if (nullptr != keyPipe)
	{
		DWORD written = 0;
		WriteFile(keyPipe, "wasdf", 5, &written, nullptr);
	}
}

void ControlWindow::load_settings()
{
	std::string driver;
	std::string interfaceName;
	std::string autoStart;
	std::ifstream file(SETTINGS_FILE);
	std::getline(file, driver);
	std::getline(file, interfaceName);
	std::getline(file, autoStart);

	int selected = 0;
	const auto &adapters = CanAdapters::get_all();
	for (std::size_t i = 0; i < adapters.size(); i++)
	{
		selected = (driver == adapters[i].driver) ? static_cast<int>(i) : selected;
	}
	SendDlgItemMessageA(window, AdapterList, CB_SETCURSEL, static_cast<WPARAM>(selected), 0);
	SetDlgItemTextA(window, InterfaceEdit, (driver == get_driver()) ? interfaceName.c_str() : CanAdapters::get_default_interface(get_driver()));
	CheckDlgButton(window, AutoStartBox, ("1" == autoStart) ? BST_CHECKED : BST_UNCHECKED);
}

void ControlWindow::save_settings() const
{
	std::ofstream(SETTINGS_FILE) << get_driver() << '\n'
	                             << get_text(InterfaceEdit) << '\n'
	                             << ((BST_CHECKED == IsDlgButtonChecked(window, AutoStartBox)) ? 1 : 0) << '\n';
}

std::string ControlWindow::get_driver() const
{
	return CanAdapters::get_all().at(static_cast<std::size_t>(SendDlgItemMessageA(window, AdapterList, CB_GETCURSEL, 0, 0))).driver;
}

std::string ControlWindow::get_text(int id) const
{
	char text[256] = {};
	GetDlgItemTextA(window, id, text, sizeof(text));
	return text;
}

void ControlWindow::show_state(const std::string &status)
{
	const BOOL isRunning = (nullptr != process) ? TRUE : FALSE;

	SetDlgItemTextA(window, StatusText, status.c_str());
	EnableWindow(GetDlgItem(window, AdapterList), !isRunning);
	EnableWindow(GetDlgItem(window, InterfaceEdit), !isRunning);
	EnableWindow(GetDlgItem(window, StartButton), !isRunning);
	EnableWindow(GetDlgItem(window, StopButton), isRunning && (0 == stopTime_ms));
	SetFocus(window); // A disabled control would keep the focus, and lose the keys
}

void ControlWindow::start_game()
{
	save_settings();
	SetDlgItemTextA(window, LogText, "");

	const std::string interfaceName = get_text(InterfaceEdit);
	if (std::string::npos != interfaceName.find_first_of("\"\\"))
	{
		show_state("Invalid address");
		return;
	}
	char path[MAX_PATH] = {};
	GetModuleFileNameA(nullptr, path, MAX_PATH);
	std::string command = "\"" + std::string(path) + "\" --stop-with-window --driver " + get_driver() + " --interface \"" + interfaceName + "\"";

	SECURITY_ATTRIBUTES inherited = { sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
	HANDLE input = nullptr;
	HANDLE output = nullptr;
	CreatePipe(&input, &keyPipe, &inherited, 0);
	CreatePipe(&logPipe, &output, &inherited, 0);
	SetHandleInformation(keyPipe, HANDLE_FLAG_INHERIT, 0);
	SetHandleInformation(logPipe, HANDLE_FLAG_INHERIT, 0);

	STARTUPINFOA startup = {};
	startup.cb = sizeof(startup);
	startup.dwFlags = STARTF_USESTDHANDLES;
	startup.hStdInput = input;
	startup.hStdOutput = output;
	startup.hStdError = output;
	PROCESS_INFORMATION information = {};
	const BOOL isStarted = CreateProcessA(nullptr, &command[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &information);
	CloseHandle(input);
	CloseHandle(output);

	stopTime_ms = 0;
	if (isStarted)
	{
		CloseHandle(information.hThread);
		process = information.hProcess;
		show_state("Running");
	}
	else
	{
		close_game();
		show_state("Unable to start");
	}
}

void ControlWindow::stop_game()
{
	if ((nullptr != process) && (0 == stopTime_ms))
	{
		stopTime_ms = GetTickCount64();
		CloseHandle(keyPipe);
		keyPipe = nullptr;
		show_state("Stopping...");
	}
}

void ControlWindow::close_game()
{
	if (nullptr != process)
	{
		TerminateProcess(process, 1); // Does nothing if it has ended
	}
	for (HANDLE *handle : { &process, &keyPipe, &logPipe })
	{
		if (nullptr != *handle)
		{
			CloseHandle(*handle);
			*handle = nullptr;
		}
	}
	stopTime_ms = 0;
}

void ControlWindow::read_log()
{
	DWORD available = 0;
	std::string text;

	while (PeekNamedPipe(logPipe, nullptr, 0, nullptr, &available, nullptr) && (available > 0))
	{
		char data[1024];
		DWORD length = 0;
		if (!ReadFile(logPipe, data, sizeof(data), &length, nullptr))
		{
			break;
		}
		text.append(data, length);
	}
	if (!text.empty())
	{
		add_to_log(text);
	}
}

void ControlWindow::add_to_log(const std::string &text)
{
	const HWND log = GetDlgItem(window, LogText);

	if (GetWindowTextLengthA(log) > MAX_LOG_LENGTH)
	{
		SendMessageA(log, EM_SETSEL, 0, MAX_LOG_LENGTH / 2);
		SendMessageA(log, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(""));
	}
	const int end = GetWindowTextLengthA(log);
	SendMessageA(log, EM_SETSEL, static_cast<WPARAM>(end), end);
	SendMessageA(log, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(text.c_str()));
}

#endif
