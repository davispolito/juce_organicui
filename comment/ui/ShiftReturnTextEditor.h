/*
  ==============================================================================

    ShiftReturnTextEditor.h

    The text editor of a comment: Shift+Return adds a line, Return ends editing.
    JUCE 7 (Ben Kuper's) had TextEditor::setShiftReturnKeyStartsNewLine; JUCE 8 does
    not, and its TextEditor ignores Return when a modifier key is held.

  ==============================================================================
*/

#pragma once

class ShiftReturnTextEditor :
	public juce::TextEditor
{
public:
	bool keyPressed(const juce::KeyPress& key) override
	{
		if (!key.isKeyCode(juce::KeyPress::returnKey) || isReadOnly()) return juce::TextEditor::keyPressed(key);

		if (key.getModifiers().isShiftDown())
		{
			newTransaction();
			insertTextAtCaret("\n");
			return true;
		}

		//Return with another modifier key ends editing too
		return juce::TextEditor::keyPressed(juce::KeyPress(juce::KeyPress::returnKey));
	}
};
