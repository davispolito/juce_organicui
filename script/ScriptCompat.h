#pragma once

//JUCE 8's script engine is standard JavaScript. JUCE 7's, which existing scripts were written
//for, had its own functions and some different meanings. install() gives a new engine those
//back. Call it for every engine, before any script code runs.
namespace ScriptCompat
{
	juce::Result install(juce::JavascriptEngine& engine);
}
