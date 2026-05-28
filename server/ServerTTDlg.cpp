
// ServerTTDlg.cpp : implementation file
//

#include "pch.h"
#include "framework.h"
#include "ServerTT.h"
#include "ServerTTDlg.h"
#include "afxdialogex.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

#include <winsock2.h>

#define PORT 10			// Порт по умолчанию
#define DATA_BUFSIZE 8192 	// Размер буфера по умолчанию

int  iPort = PORT; 	 // Порт для прослушивания подключений
bool bPrint = false; // Выводить ли сообщения клиентов

typedef struct _SOCKET_INFORMATION {
	BOOL RecvPosted;
	CHAR Buffer[DATA_BUFSIZE];
	WSABUF DataBuf;
	SOCKET Socket;
	DWORD BytesSEND;
	DWORD BytesRECV;
	_SOCKET_INFORMATION* Next;
} SOCKET_INFORMATION, * LPSOCKET_INFORMATION;

#define WM_SOCKET (WM_USER + 1)  // Сообщение о событии

void CreateSocketInformation(SOCKET s, char* Str,
	CListBox* pLB);
LPSOCKET_INFORMATION GetSocketInformation(SOCKET s,
	char* Str, CListBox* pLB);
void FreeSocketInformation(SOCKET s, char* Str,
	CListBox* pLB);

HWND MakeWorkerWindow(char* Str, CListBox* pLB);
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg,
	WPARAM wParam, LPARAM lParam);

LPSOCKET_INFORMATION SocketInfoList;

HWND   hWnd_LB;  // Для вывода в других потоках

UINT ListenThread(PVOID lpParam);

// CServerDlg dialog

#define MAX_ROOMS 5

struct GameRoom { //комнаты
	SOCKET Players[2];
	char   Board[9];
	int    CurrentPlayer;
	BOOL   Active;
	int    ID;
};

GameRoom g_Rooms[MAX_ROOMS];

void    InitRooms();
BOOL    CheckWin(char* board);
BOOL    CheckDraw(char* board);
void    BroadcastBoard(GameRoom* room, char* Str, CListBox* pLB);
GameRoom* FindRoom(SOCKET s);
GameRoom* FindFreeRoom();


// CAboutDlg dialog used for App About

class CAboutDlg : public CDialogEx
{
public:
	CAboutDlg();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_ABOUTBOX };
#endif

	protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

// Implementation
protected:
	DECLARE_MESSAGE_MAP()
};

CAboutDlg::CAboutDlg() : CDialogEx(IDD_ABOUTBOX)
{
}

void CAboutDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(CAboutDlg, CDialogEx)
END_MESSAGE_MAP()


// CServerTTDlg dialog



CServerTTDlg::CServerTTDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_SERVERTT_DIALOG, pParent)
{
	m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
}

void CServerTTDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_LISTBOX, m_ListBox);
}

BEGIN_MESSAGE_MAP(CServerTTDlg, CDialogEx)
	ON_WM_SYSCOMMAND()//
	ON_WM_PAINT()
	ON_WM_QUERYDRAGICON()
	ON_BN_CLICKED(IDC_START, &CServerTTDlg::OnBnClickedStart)
END_MESSAGE_MAP()


// CServerTTDlg message handlers

BOOL CServerTTDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	// Add "About..." menu item to system menu.

	// IDM_ABOUTBOX must be in the system command range.
	ASSERT((IDM_ABOUTBOX & 0xFFF0) == IDM_ABOUTBOX);
	ASSERT(IDM_ABOUTBOX < 0xF000);

	CMenu* pSysMenu = GetSystemMenu(FALSE);
	if (pSysMenu != nullptr)
	{
		BOOL bNameValid;
		CString strAboutMenu;
		bNameValid = strAboutMenu.LoadString(IDS_ABOUTBOX);
		ASSERT(bNameValid);
		if (!strAboutMenu.IsEmpty())
		{
			pSysMenu->AppendMenu(MF_SEPARATOR);
			pSysMenu->AppendMenu(MF_STRING, IDM_ABOUTBOX, strAboutMenu);
		}
	}

	// Set the icon for this dialog.  The framework does this automatically
	//  when the application's main window is not a dialog
	SetIcon(m_hIcon, TRUE);			// Set big icon
	SetIcon(m_hIcon, FALSE);		// Set small icon

	// TODO: Add extra initialization here

	char Str[128];

	sprintf_s(Str, sizeof(Str), "%d", iPort);
	GetDlgItem(IDC_PORT)->SetWindowText(Str);

	return TRUE;  // return TRUE  unless you set the focus to a control
}

void CServerTTDlg::OnSysCommand(UINT nID, LPARAM lParam)
{
	if ((nID & 0xFFF0) == IDM_ABOUTBOX)
	{
		CAboutDlg dlgAbout;
		dlgAbout.DoModal();
	}
	else
	{
		CDialogEx::OnSysCommand(nID, lParam);
	}
}

// If you add a minimize button to your dialog, you will need the code below
//  to draw the icon.  For MFC applications using the document/view model,
//  this is automatically done for you by the framework.

void CServerTTDlg::OnPaint()
{
	if (IsIconic())
	{
		CPaintDC dc(this); // device context for painting

		SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

		// Center icon in client rectangle
		int cxIcon = GetSystemMetrics(SM_CXICON);
		int cyIcon = GetSystemMetrics(SM_CYICON);
		CRect rect;
		GetClientRect(&rect);
		int x = (rect.Width() - cxIcon + 1) / 2;
		int y = (rect.Height() - cyIcon + 1) / 2;

		// Draw the icon
		dc.DrawIcon(x, y, m_hIcon);
	}
	else
	{
		CDialogEx::OnPaint();
	}
}

// The system calls this function to obtain the cursor to display while the user drags
//  the minimized window.
HCURSOR CServerTTDlg::OnQueryDragIcon()
{
	return static_cast<HCURSOR>(m_hIcon);
}


void CServerTTDlg::OnBnClickedStart()
{
	// TODO: Add your control notification handler code here
	char Str[81];

	hWnd_LB = m_ListBox.m_hWnd;  // Для ListenThread
	GetDlgItem(IDC_PORT)->GetWindowText(Str, sizeof(Str));
	iPort = atoi(Str);
	if (iPort <= 0 || iPort >= 0x10000)
	{
		AfxMessageBox("Incorrect Port number");
		return;
	}

	InitRooms();


	AfxBeginThread(ListenThread, NULL);

	GetDlgItem(IDC_START)->EnableWindow(false);
}

UINT ListenThread(PVOID lpParam)
{
	MSG msg;
	DWORD Ret;
	SOCKET Listen;
	SOCKADDR_IN InternetAddr;
	HWND Window;
	WSADATA wsaData;

	char  Str[200];
	CListBox* pLB =
		(CListBox*)(CListBox::FromHandle(hWnd_LB));

	if ((Window = MakeWorkerWindow(Str, pLB)) == NULL)
		return 1;

	if ((Ret = WSAStartup(0x0202, &wsaData)) != 0)
	{
		sprintf_s(Str, sizeof(Str),
			"WSAStartup failed with error %d", Ret);
		pLB->AddString(Str);
		return 1;
	}

	if ((Listen = socket(PF_INET, SOCK_STREAM, 0)) ==
		INVALID_SOCKET)
	{
		sprintf_s(Str, sizeof(Str),
			"socket() failed with error %d",
			WSAGetLastError());
		pLB->AddString(Str);
		return 1;
	}

	WSAAsyncSelect(Listen, Window, WM_SOCKET,
		FD_ACCEPT | FD_CLOSE);

	InternetAddr.sin_family = AF_INET;
	InternetAddr.sin_addr.s_addr = htonl(INADDR_ANY);
	InternetAddr.sin_port = htons(iPort);

	if (bind(Listen, (PSOCKADDR)&InternetAddr,
		sizeof(InternetAddr)) == SOCKET_ERROR)
	{
		sprintf_s(Str, sizeof(Str),
			"bind() failed with error %d",
			WSAGetLastError());
		pLB->AddString(Str);
		return 1;
	}

	if (listen(Listen, 5))
	{
		sprintf_s(Str, sizeof(Str),
			"listen() failed with error %d",
			WSAGetLastError());
		pLB->AddString(Str);
		return 1;
	}

	while (Ret = GetMessage(&msg, NULL, 0, 0))
	{
		if (Ret == -1)
		{
			sprintf_s(Str, sizeof(Str),
				"GetMessage() failed with error %d",
				GetLastError());
			pLB->AddString(Str);
			return 1;
		}
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}
	return 0;
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg,
	WPARAM wParam, LPARAM lParam)
{
	SOCKET Accept;
	LPSOCKET_INFORMATION SocketInfo;
	DWORD RecvBytes, SendBytes;
	DWORD Flags;

	char  Str[200];
	CListBox* pLB =
		(CListBox*)(CListBox::FromHandle(hWnd_LB));

	if (uMsg == WM_SOCKET)
	{
		if (WSAGETSELECTERROR(lParam))
		{
			sprintf_s(Str, sizeof(Str),
				"Socket failed with error %d",
				WSAGETSELECTERROR(lParam));
			pLB->AddString(Str);
			GameRoom* room = FindRoom(wParam);
			if (room)
			{
				int disc = (wParam == room->Players[0]) ? 0 : 1;
				int other = 1 - disc;
				if (room->Players[other] != INVALID_SOCKET)
					send(room->Players[other], "QUIT\n", 5, 0);
				room->Players[disc] = INVALID_SOCKET;
				room->Active = FALSE;
				pLB->AddString("Игрок отключился — игра окончена.");
			}
			FreeSocketInformation(wParam, Str, pLB);
		}
		else
		{
			switch (WSAGETSELECTEVENT(lParam))
			{
			case FD_ACCEPT:
			{
				if ((Accept = accept(wParam, NULL, NULL)) == INVALID_SOCKET)
				{
					sprintf_s(Str, sizeof(Str), "accept() failed with error %d",
						WSAGetLastError());
					pLB->AddString(Str);
					break;
				}

				GameRoom* room = FindFreeRoom();
				if (!room)
				{
					pLB->AddString("Все комнаты заняты — отклоняем.");
					send(Accept, "FULL\n", 5, 0);
					closesocket(Accept);
					break;
				}

				CreateSocketInformation(Accept, Str, pLB);
				WSAAsyncSelect(Accept, hwnd, WM_SOCKET, FD_READ | FD_WRITE | FD_CLOSE);

				if (room->Players[0] == INVALID_SOCKET)
				{
					room->Players[0] = Accept;
					sprintf_s(Str, sizeof(Str), "Комната %d: игрок 1 подключён", room->ID);
					pLB->AddString(Str);
					send(Accept, "WAIT\n", 5, 0);
				}
				else
				{
					room->Players[1] = Accept;
					room->Active = TRUE;
					room->CurrentPlayer = 0;
					memset(room->Board, ' ', 9);
					sprintf_s(Str, sizeof(Str), "Комната %d: игрок 2 подключён, игра начинается!", room->ID);
					pLB->AddString(Str);
					send(room->Players[0], "YOU:0\n", 6, 0);
					send(room->Players[1], "YOU:1\n", 6, 0);
					BroadcastBoard(room, Str, pLB);
				}
				break;
			}
			case FD_READ:
			{
				SocketInfo = GetSocketInformation(wParam, Str, pLB);
				if (!SocketInfo) break;

				GameRoom* room = FindRoom(wParam);
				if (!room) break;

				int playerIdx = (wParam == room->Players[0]) ? 0 : 1;

				if (!room->Active || playerIdx != room->CurrentPlayer)
				{
					recv(wParam, SocketInfo->Buffer, DATA_BUFSIZE, 0);
					break;
				}

				SocketInfo->DataBuf.buf = SocketInfo->Buffer;
				SocketInfo->DataBuf.len = DATA_BUFSIZE;
				Flags = 0;
				if (WSARecv(SocketInfo->Socket, &(SocketInfo->DataBuf), 1,
					&RecvBytes, &Flags, NULL, NULL) == SOCKET_ERROR)
				{
					if (WSAGetLastError() != WSAEWOULDBLOCK)
					{
						int disc = (wParam == room->Players[0]) ? 0 : 1;
						int other = 1 - disc;
						if (room->Players[other] != INVALID_SOCKET)
							send(room->Players[other], "QUIT\n", 5, 0);
						room->Players[disc] = INVALID_SOCKET;
						room->Active = FALSE;
						FreeSocketInformation(wParam, Str, pLB);
						return 0;
					}
					break;
				}

				char cellChar = SocketInfo->Buffer[0];
				if (cellChar < '0' || cellChar > '8') break;
				int cell = cellChar - '0';

				if (room->Board[cell] != ' ')
				{
					send(wParam, "BUSY\n", 5, 0);
					break;
				}

				room->Board[cell] = (playerIdx == 0) ? 'X' : 'O';
				sprintf_s(Str, sizeof(Str), "Комната %d: игрок %d -> клетка %d",
					room->ID, playerIdx + 1, cell);
				pLB->AddString(Str);

				if (CheckWin(room->Board))
				{
					room->Active = FALSE;
					BroadcastBoard(room, Str, pLB);
					send(room->Players[playerIdx], "WIN\n", 4, 0);
					send(room->Players[1 - playerIdx], "LOSE\n", 5, 0);
					pLB->AddString("Игра завершена: есть победитель.");
					break;
				}
				if (CheckDraw(room->Board))
				{
					room->Active = FALSE;
					BroadcastBoard(room, Str, pLB);
					send(room->Players[0], "DRAW\n", 5, 0);
					send(room->Players[1], "DRAW\n", 5, 0);
					pLB->AddString("Ничья!");
					break;
				}

				room->CurrentPlayer = 1 - room->CurrentPlayer;
				BroadcastBoard(room, Str, pLB);
				break;
			}

			case FD_WRITE:
			{
				//отправка через BroadcastBoard()
				break;
			}

			case FD_CLOSE:
			{
				sprintf_s(Str, sizeof(Str), "Закрытие сокета %d", wParam);
				pLB->AddString(Str);

				GameRoom* room = FindRoom(wParam);
				if (room && room->Players[0] != INVALID_SOCKET &&
					room->Players[1] != INVALID_SOCKET)
				{
					int disc = (wParam == room->Players[0]) ? 0 : 1;
					int other = 1 - disc;
					if (room->Players[disc] != INVALID_SOCKET)
					{
						if (room->Players[other] != INVALID_SOCKET)
							send(room->Players[other], "QUIT\n", 5, 0);
						room->Players[disc] = INVALID_SOCKET;
						room->Active = FALSE;
						pLB->AddString("Игрок отключился — игра окончена.");
					}
				}
				FreeSocketInformation(wParam, Str, pLB);
				break;
			}

			}
		}
		return 0;
	}

	return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

void CreateSocketInformation(SOCKET s, char* Str,
	CListBox* pLB)
{
	LPSOCKET_INFORMATION SI;

	if ((SI = (LPSOCKET_INFORMATION)GlobalAlloc(GPTR,
		sizeof(SOCKET_INFORMATION))) == NULL)
	{
		sprintf_s(Str, sizeof(Str),
			"GlobalAlloc() failed with error %d",
			GetLastError());
		pLB->AddString(Str);
		return;
	}

	// Подготовка структуры для использования.

	SI->Socket = s;
	SI->RecvPosted = FALSE;
	SI->BytesSEND = 0;
	SI->BytesRECV = 0;

	SI->Next = SocketInfoList;

	SocketInfoList = SI;
}

LPSOCKET_INFORMATION GetSocketInformation(SOCKET s,
	char* Str, CListBox* pLB)
{
	SOCKET_INFORMATION* SI = SocketInfoList;
	while (SI)
	{
		if (SI->Socket == s)
			return SI;
		SI = SI->Next;
	}
	return NULL;
}

void FreeSocketInformation(SOCKET s, char* Str,
	CListBox* pLB)
{
	SOCKET_INFORMATION* SI = SocketInfoList;
	SOCKET_INFORMATION* PrevSI = NULL;

	while (SI)
	{
		if (SI->Socket == s)
		{
			if (PrevSI)
				PrevSI->Next = SI->Next;
			else
				SocketInfoList = SI->Next;

			closesocket(SI->Socket);
			GlobalFree(SI);
			return;
		}
		PrevSI = SI;
		SI = SI->Next;
	}
}

HWND MakeWorkerWindow(char* Str, CListBox* pLB)
{
	WNDCLASS wndclass;
	CHAR* ProviderClass = "AsyncSelect";
	HWND Window;

	wndclass.style = CS_HREDRAW | CS_VREDRAW;
	wndclass.lpfnWndProc = (WNDPROC)WindowProc;
	wndclass.cbClsExtra = 0;
	wndclass.cbWndExtra = 0;
	wndclass.hInstance = NULL;
	wndclass.hIcon = LoadIcon(NULL, IDI_APPLICATION);
	wndclass.hCursor = LoadCursor(NULL, IDC_ARROW);
	wndclass.hbrBackground =
		(HBRUSH)GetStockObject(WHITE_BRUSH);
	wndclass.lpszMenuName = NULL;
	wndclass.lpszClassName = ProviderClass;

	if (RegisterClass(&wndclass) == 0)
	{
		sprintf_s(Str, sizeof(Str),
			"RegisterClass() failed with error %d",
			GetLastError());
		pLB->AddString(Str);
		return NULL;
	}

	// Собственно создание окна.
	if ((Window = CreateWindow(
		ProviderClass,
		"",
		WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		NULL,
		NULL,
		NULL,
		NULL)) == NULL)
	{
		sprintf_s(Str, sizeof(Str),
			"CreateWindow() failed with error %d",
			GetLastError());
		pLB->AddString(Str);
		return NULL;
	}

	return Window;
}


void InitRooms()
{
	for (int i = 0; i < MAX_ROOMS; i++)
	{
		g_Rooms[i].Players[0] = INVALID_SOCKET;
		g_Rooms[i].Players[1] = INVALID_SOCKET;
		g_Rooms[i].Active = FALSE;
		g_Rooms[i].CurrentPlayer = 0;
		g_Rooms[i].ID = i;
		memset(g_Rooms[i].Board, ' ', 9);
	}
}

GameRoom* FindRoom(SOCKET s)
{
	for (int i = 0; i < MAX_ROOMS; i++)
		if (g_Rooms[i].Players[0] == s ||
			g_Rooms[i].Players[1] == s)
			return &g_Rooms[i];
	return nullptr;
}

GameRoom* FindFreeRoom()
{
	for (int i = 0; i < MAX_ROOMS; i++)
		if (g_Rooms[i].Players[0] == INVALID_SOCKET ||
			g_Rooms[i].Players[1] == INVALID_SOCKET)
			return &g_Rooms[i];
	return nullptr;
}

BOOL CheckWin(char* board)
{
	int wins[8][3] = {
		{0,1,2}, {3,4,5}, {6,7,8},
		{0,3,6}, {1,4,7}, {2,5,8},
		{0,4,8}, {2,4,6}
	};
	for (int i = 0; i < 8; i++)
	{
		char a = board[wins[i][0]];
		if (a != ' ' &&
			a == board[wins[i][1]] &&
			a == board[wins[i][2]])
			return TRUE;
	}
	return FALSE;
}

BOOL CheckDraw(char* board)
{
	for (int i = 0; i < 9; i++)
		if (board[i] == ' ') return FALSE;
	return TRUE;
}

void BroadcastBoard(GameRoom* room, char* Str, CListBox* pLB)
{
	char msg[64];
	sprintf_s(msg, sizeof(msg),
		"BOARD:%.9s\nTURN:%d\n",
		room->Board, room->CurrentPlayer);
	for (int i = 0; i < 2; i++)
		if (room->Players[i] != INVALID_SOCKET)
			send(room->Players[i], msg, (int)strlen(msg), 0);
}