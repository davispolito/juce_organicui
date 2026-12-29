#pragma once

class CrashDumpUploader
{
public:
	juce_DeclareSingleton(CrashDumpUploader, true);

	CrashDumpUploader();
	~CrashDumpUploader();

	GlobalSettings::CrashAction crashAction;

	juce::File traceFile;
	juce::File dumpFile;
	juce::File recoveredFile;

	void init();

#if JUCE_WINDOWS
	void handleCrash(void * e);
#else
	void handleCrash(int signum);
#endif

	void exitApp();

	class CrashWindow :
		public juce::Component,
		public juce::Button::Listener
	{
	public:
		CrashWindow();

		juce::TextEditor text;
		juce::TextButton closeBT;
		juce::TextButton recoverBT;

		void paint(juce::Graphics& g) override;
		void resized() override;
		void buttonClicked(juce::Button* bt) override;

		JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrashWindow)
	};

	std::unique_ptr<CrashWindow> w;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrashDumpUploader)

};