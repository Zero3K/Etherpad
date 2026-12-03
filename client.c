#define _WIN32_WINNT 0x0600
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <limits.h>
#include <stdlib.h>
#include <wchar.h>
#include "etherpad.h"
#include "resource.h"
#pragma comment(lib, "ws2_32.lib")

static void set_status(HWND dialog, const WCHAR* status)
{
	SetDlgItemTextW(dialog, IDC_STATUS, status);
}

static void send_clipboard(HWND dialog)
{
	WCHAR address[64], port_text[8];
	WCHAR* clip;
	WCHAR* end;
	unsigned long port;
	struct sockaddr_in server;
	SOCKET socket_handle = INVALID_SOCKET;
	char* bytes = NULL;
	size_t clip_size;
	int clip_length, bytes_length, sent = 0;
	int result;

	GetDlgItemTextW(dialog, IDC_ADDRESS, address, sizeof(address) / sizeof(address[0]));
	GetDlgItemTextW(dialog, IDC_PORT, port_text, sizeof(port_text) / sizeof(port_text[0]));
	port = wcstoul(port_text, &end, 10);
	if (port_text[0] == L'\0' || wcslen(port_text) > 5 || *end != L'\0' ||
		port < 1 || port > 65535)
	{
		set_status(dialog, L"Enter a valid server port.");
		return;
	}

	ZeroMemory(&server, sizeof(server));
	server.sin_family = AF_INET;
	server.sin_port = htons((u_short)port);
	if (InetPtonW(AF_INET, address, &server.sin_addr) != 1)
	{
		set_status(dialog, L"Enter a valid IPv4 server address.");
		return;
	}

	clip = get_clipboard_data();
	if (!clip)
	{
		set_status(dialog, L"The clipboard does not contain text.");
		return;
	}

	clip_size = wcslen(clip);
	if (clip_size > INT_MAX)
	{
		set_status(dialog, L"Clipboard text is too large to send.");
		return;
	}
	clip_length = (int)clip_size;
	bytes_length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, clip, clip_length,
		NULL, 0, NULL, NULL);
	if (bytes_length <= 0)
	{
		set_status(dialog, L"Could not convert clipboard text to UTF-8.");
		return;
	}

	bytes = (char*)malloc(bytes_length);
	if (!bytes)
	{
		set_status(dialog, L"Not enough memory to send clipboard text.");
		return;
	}
	if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, clip, clip_length,
		bytes, bytes_length, NULL, NULL))
	{
		set_status(dialog, L"Could not convert clipboard text to UTF-8.");
		free(bytes);
		return;
	}

	socket_handle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (socket_handle == INVALID_SOCKET || connect(socket_handle, (struct sockaddr*)&server,
		sizeof(server)) == SOCKET_ERROR)
	{
		set_status(dialog, L"Could not connect to the Etherpad server.");
		goto cleanup;
	}

	while (sent < bytes_length)
	{
		result = send(socket_handle, bytes + sent, bytes_length - sent, 0);
		if (result == SOCKET_ERROR || result == 0)
		{
			set_status(dialog, L"Could not send clipboard text.");
			goto cleanup;
		}
		sent += result;
	}
	set_status(dialog, L"Clipboard sent successfully.");

cleanup:
	if (socket_handle != INVALID_SOCKET)
		closesocket(socket_handle);
	free(bytes);
}

static INT_PTR CALLBACK dialog_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
	(void)lparam;
	switch (message)
	{
	case WM_INITDIALOG:
		SetDlgItemTextW(dialog, IDC_ADDRESS, L"127.0.0.1");
		SetDlgItemTextW(dialog, IDC_PORT, L"3028");
		set_status(dialog, L"Ready.");
		return TRUE;
	case WM_COMMAND:
		switch (LOWORD(wparam))
		{
		case IDC_SEND:
			send_clipboard(dialog);
			return TRUE;
		case IDCANCEL:
			EndDialog(dialog, 0);
			return TRUE;
		}
		break;
	}
	return FALSE;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous_instance, PWSTR command_line, int show_command)
{
	WSADATA wsa;
	int result;
	(void)previous_instance;
	(void)command_line;
	(void)show_command;

	result = WSAStartup(MAKEWORD(2, 2), &wsa);
	if (result != 0)
	{
		MessageBoxW(NULL, L"Could not initialize Winsock.", L"Etherpad", MB_ICONERROR | MB_OK);
		return 1;
	}

	result = (int)DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_MAIN), NULL, dialog_proc, 0);
	WSACleanup();
	return result == -1 ? 1 : 0;
}
