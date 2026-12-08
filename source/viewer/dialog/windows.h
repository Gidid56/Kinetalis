#pragma once
#include <string>
#include <optional>
#include <shobjidl.h> // IFileSaveDialog

namespace viewer::dialog
{
std::optional<std::wstring> show_save_file_dialog_windows(
    const wchar_t* dialog_title,
    const wchar_t* default_file_name,
    const wchar_t* default_extension,
    const COMDLG_FILTERSPEC* filters,
    UINT filter_count);
}
