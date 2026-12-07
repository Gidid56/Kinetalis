#pragma once
#include <string>
#include <optional>
#include <shobjidl.h> // IFileSaveDialog

namespace viewer::dialog
{
std::optional<std::wstring> ShowSaveFileDialog_Windows(
    const wchar_t* dialogTitle,
    const wchar_t* defaultFileName,
    const wchar_t* defaultExtension,
    const COMDLG_FILTERSPEC* filters,
    UINT filterCount);
}
