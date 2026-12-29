/*
  ==============================================================================

	CrashHandler.cpp
	Created: 29 Oct 2017 1:40:04pm
	Author:  Ben

  ==============================================================================
*/

#include "JuceHeader.h"
#include "CrashHandler.h"

#if JUCE_WINDOWS
#include <windows.h> 
#include <DbgHelp.h>
#include <tchar.h>
#endif

#if JUCE_WINDOWS
LONG WINAPI handleCrashStatic(LPEXCEPTION_POINTERS e);
void createDumpAndStrackTrace(void* e, File dumpFile, File traceFile);
#else
void handleCrashStatic(int signum);
void createDumpAndStrackTrace(int signum, File dumpFile, File traceFile);
#endif

juce_ImplementSingleton(CrashDumpUploader)
OrganicApplication::MainWindow* getMainWindow();

// cmixer: the crash log and the recovered project stay on this machine. Nothing is sent.
CrashDumpUploader::CrashDumpUploader()
{

}

CrashDumpUploader::~CrashDumpUploader()
{
}

void CrashDumpUploader::init()
{
	SystemStats::setApplicationCrashHandler((SystemStats::CrashHandlerFunction)handleCrashStatic);
}

#if JUCE_WINDOWS
LONG WINAPI handleCrashStatic(LPEXCEPTION_POINTERS e)
#else
void handleCrashStatic(int e)
#endif
{

#if JUCE_WINDOWS
	CrashDumpUploader::getInstance()->handleCrash(e);
	return EXCEPTION_EXECUTE_HANDLER;
#else
	CrashDumpUploader::getInstance()->handleCrash(e);
#endif
}

#if JUCE_WINDOWS
void CrashDumpUploader::handleCrash(void* e)
#else
void CrashDumpUploader::handleCrash(int e)
#endif
{
	//create recovered file 
	File f = Engine::mainEngine->getFile();

	recoveredFile = f.existsAsFile() ? f.getParentDirectory().getChildFile(f.getFileNameWithoutExtension() + "_recovered" + f.getFileExtension()) : File::getSpecialLocation(File::userDocumentsDirectory).getChildFile(getApp().appProperties->getStorageParameters().applicationName + "/recovered_session" + Engine::mainEngine->fileExtension);

	// Capture the original exception before serialising the potentially damaged
	// engine state. Recovery saving can itself fail during a crash.
	traceFile = recoveredFile.getParentDirectory().getChildFile("crashlog.txt");
#if JUCE_WINDOWS
	dumpFile = recoveredFile.getParentDirectory().getChildFile("crashlog.dmp");
#else
	dumpFile = File();
#endif
	if (traceFile.existsAsFile()) traceFile.deleteFile();
	if (dumpFile.existsAsFile()) dumpFile.deleteFile();
	createDumpAndStrackTrace(e, dumpFile, traceFile);

	if (recoveredFile.existsAsFile()) recoveredFile.deleteFile();

	var data = Engine::mainEngine->getJSONData();
	std::unique_ptr<OutputStream> os(recoveredFile.createOutputStream());
	if (os != nullptr)
	{
		JSON::writeToStream(*os, data, false);
		os->flush();
	}


	LOGERROR("A Crash happened !");
	LOGERROR(SystemStats::getStackBacktrace());

	//Let the app handle app-specific actions for crash
	getApp().handleCrashed();


	crashAction = GlobalSettings::getInstance()->actionOnCrash->getValueDataAsEnum<GlobalSettings::CrashAction>();


	if (getApp().useWindow && crashAction == GlobalSettings::REPORT)
	{
		w.reset(new CrashWindow());
		DialogWindow::showDialog(getApp().getApplicationName() + " crashed", w.get(), getMainWindow(), BG_COLOR, true);

		MessageManager::getInstance()->runDispatchLoop();
	}

	exitApp();
}

void CrashDumpUploader::exitApp()
{
	File curFile;

	if (Engine::mainEngine != nullptr)
	{
		curFile = Engine::mainEngine->getFile();
		Engine::mainEngine->clear();
	}

	if (crashAction == GlobalSettings::RECOVER && recoveredFile.exists())
	{
		File::getSpecialLocation(File::currentApplicationFile).startAsProcess("-c \"" + recoveredFile.getFullPathName() + "\"");
	}
	else if (crashAction == GlobalSettings::REOPEN && curFile.exists())
	{
		File::getSpecialLocation(File::currentApplicationFile).startAsProcess("-c \"" + curFile.getFullPathName() + "\"");
	}

	getApp().quit();
}

#if JUCE_WINDOWS
void createDumpAndStrackTrace(void* ev, File dumpFile, File traceFile)
#else
void createDumpAndStrackTrace(int signum, File dumpFile, File traceFile)
#endif
{

#if JUCE_WINDOWS

	LPEXCEPTION_POINTERS exceptionPointers = (LPEXCEPTION_POINTERS)ev;

	HANDLE hFile = CreateFile(dumpFile.getFullPathName().getCharPointer(), GENERIC_READ | GENERIC_WRITE,
		0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

	if (hFile != nullptr && hFile != INVALID_HANDLE_VALUE)
	{
		MINIDUMP_EXCEPTION_INFORMATION exceptionInformation;

		exceptionInformation.ThreadId = GetCurrentThreadId();
		exceptionInformation.ExceptionPointers = exceptionPointers;
		exceptionInformation.ClientPointers = FALSE;

		MINIDUMP_TYPE dumpType = MiniDumpNormal;

		BOOL dumpWriteResult = MiniDumpWriteDump(GetCurrentProcess(),
			GetCurrentProcessId(),
			hFile,
			dumpType,
			exceptionPointers != nullptr ? &exceptionInformation : 0,
			nullptr,
			nullptr);

		if (!dumpWriteResult)
			_tprintf(_T("MiniDumpWriteDump failed. Error: %u \n"), GetLastError());
		else
			_tprintf(_T("Minidump created.\n"));

		CloseHandle(hFile);
	}
	else
	{
		_tprintf(_T("CreateFile failed. Error: %u \n"), GetLastError());
	}
#endif


	//Stack trace

	DBG("Create Stack trace here !");
	String stackTrace = SystemStats::getStackBacktrace();

	FileOutputStream fos(traceFile);
	if (fos.openedOk())
	{
		fos.writeText(stackTrace, false, false, "\n");
		fos.flush();
	}
}


CrashDumpUploader::CrashWindow::CrashWindow() :
	closeBT("Close"),
	recoverBT("Open the recovered project")
{
	closeBT.addListener(this);
	addAndMakeVisible(&closeBT);

#if !JUCE_MAC
	recoverBT.addListener(this);
	addAndMakeVisible(&recoverBT);
#endif

	auto* handler = CrashDumpUploader::getInstance();
	String message = getApp().getApplicationName() + " has to close.\n\n";
	if (handler->recoveredFile.existsAsFile()) message << "Your project was saved as it was at that moment:\n" << handler->recoveredFile.getFullPathName() << "\n\n";
	if (handler->traceFile.existsAsFile()) message << "What happened is written in:\n" << handler->traceFile.getFullPathName() << "\n\n";
	message << "Nothing was sent anywhere.";

	text.setMultiLine(true);
	text.setReadOnly(true);   // the paths can be selected and copied
	text.setColour(text.backgroundColourId, BG_COLOR);
	text.setColour(text.textColourId, TEXT_COLOR.brighter());
	text.setColour(text.outlineColourId, BG_COLOR);
	text.setFont(Font(15.0f));
	text.setText(message, dontSendNotification);
	addAndMakeVisible(text);

	setSize(620, 260);
}

void CrashDumpUploader::CrashWindow::paint(Graphics& g)
{
	g.fillAll(BG_COLOR);
}

void CrashDumpUploader::CrashWindow::resized()
{
	juce::Rectangle<int> r = getLocalBounds().reduced(16);
	juce::Rectangle<int> br = r.removeFromBottom(28);
	closeBT.setBounds(br.removeFromRight(100));
#if !JUCE_MAC
	br.removeFromRight(8);
	recoverBT.setBounds(br.removeFromRight(200));
#endif
	r.removeFromBottom(10);
	text.setBounds(r);
}

void CrashDumpUploader::CrashWindow::buttonClicked(Button* bt)
{
	CrashDumpUploader::getInstance()->crashAction = bt == &recoverBT ? GlobalSettings::RECOVER : GlobalSettings::KILL;
	if (DialogWindow* dw = findParentComponentOfClass<DialogWindow>()) dw->exitModalState(0);
	MessageManager::getInstance()->stopDispatchLoop();
}
