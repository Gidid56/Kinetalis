#include "pch.h"

#include "windows.h"

// Windows headers
#include <windows.h>

std::optional<std::wstring> viewer::dialog::show_save_file_dialog_windows(
    const wchar_t* dialog_title,
    const wchar_t* default_file_name,
    const wchar_t* default_extension,
    const COMDLG_FILTERSPEC* filters,
    UINT filter_count)
{
    // Ensure COM is initialized on THIS thread.
    // If your app already initializes COM elsewhere, remove these two lines
    // (or keep them, but handle RPC_E_CHANGED_MODE gracefully).
    HRESULT hr_co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool did_init_com = SUCCEEDED(hr_co);

    IFileSaveDialog* dialog = nullptr;
    HRESULT hr = CoCreateInstance(
        CLSID_FileSaveDialog,
        nullptr,
        CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&dialog));
    if (FAILED(hr))
    {
        if (did_init_com)
            CoUninitialize();
        return std::nullopt;
    }

    // Title
    if (dialog_title)
    {
        dialog->SetTitle(dialog_title);
    }

    // Suggested file name
    if (default_file_name)
    {
        dialog->SetFileName(default_file_name);
    }

    // Default extension (used if user doesn't type one)
    if (default_extension)
    {
        dialog->SetDefaultExtension(default_extension); // e.g. L"csv"
    }

    // Filters (file types)
    if (filters and filter_count > 0)
    {
        dialog->SetFileTypes(filter_count, filters);
        dialog->SetFileTypeIndex(1);
    }

    // Options (overwrite prompt etc.)
    DWORD options = 0;
    dialog->GetOptions(&options);
    options |= FOS_OVERWRITEPROMPT; // "File exists, overwrite?"
    options |= FOS_PATHMUSTEXIST;   // path must exist
    options |= FOS_FORCEFILESYSTEM; // return filesystem paths
    dialog->SetOptions(options);

    // Show dialog (owner HWND can be nullptr if you don't have one handy)
    hr = dialog->Show(nullptr);
    if (FAILED(hr))
    {
        dialog->Release();
        if (did_init_com)
            CoUninitialize();
        return std::nullopt; // user cancelled or error
    }

    // Retrieve result path
    IShellItem* result_item = nullptr;
    hr = dialog->GetResult(&result_item);
    if (FAILED(hr))
    {
        dialog->Release();
        if (did_init_com)
            CoUninitialize();
        return std::nullopt;
    }

    PWSTR file_path = nullptr;
    hr = result_item->GetDisplayName(SIGDN_FILESYSPATH, &file_path);
    result_item->Release();
    dialog->Release();

    if (FAILED(hr) or not file_path)
    {
        if (did_init_com)
            CoUninitialize();
        return std::nullopt;
    }

    std::wstring path(file_path);
    CoTaskMemFree(file_path);

    if (did_init_com)
        CoUninitialize();
    return path;
}