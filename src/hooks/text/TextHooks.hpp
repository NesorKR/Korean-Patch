#pragma once

#include <string>

class MultilineBitmapFont;
class TextArea;

namespace kp::hooks {

std::string getRecordedTextAreaString(TextArea* area);
std::string getRecordedMultilineFontString(MultilineBitmapFont* label);

} // namespace kp::hooks
