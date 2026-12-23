#include "gui_application.hpp"
#include "app_resources.h"
#include "gui_command_line.hpp"
#include <commdlg.h>
#include <fstream>
#include <shobjidl.h>
#include <shlobj.h>
#include <sstream>


// Store Explorer input without launching a conversion before the user presses Start.
GuiApplication::GuiApplication(HINSTANCE value, std::wstring path, unsigned operation, bool start)
    : instance(value), initial_path(std::move(path)), operation_initial(operation),
      auto_start(start) {
}


// Dispose of GDI resources after application shutdown.
GuiApplication::~GuiApplication() {
    if (font)
        DeleteObject(font);
}


// Convert design units to current-monitor pixels.
int GuiApplication::scaled(int value) const {
    return MulDiv(value, static_cast<int>(dpi), 96);
}


// Create one common-font Unicode control.
HWND GuiApplication::create_control(const wchar_t *kind, const wchar_t *text, DWORD style, int id) {
    HWND control =
        CreateWindowExW(0, kind, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, window,
                        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance, nullptr);
    require_windows(control != nullptr, "CreateWindowExW control");
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    return control;
}


// Create the complete first-version interface without external UI dependencies.
void GuiApplication::create_controls() {
    update_font();
    path_edit = create_control(L"EDIT", initial_path.c_str(),
                               WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, PATH_EDIT);
    HWND browse_button = create_control(L"BUTTON", L"Browse...", WS_TABSTOP, BROWSE_BUTTON);
    operation_combo =
        create_control(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST, OPERATION_COMBO);
    SendMessageW(operation_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Compress to .az"));
    SendMessageW(operation_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Decompress .az"));
    SendMessageW(operation_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Verify & delete .az files"));
    SendMessageW(operation_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Verify & delete original files"));
    SendMessageW(operation_combo, CB_SETCURSEL, operation_initial, 0);
    check_combo = create_control(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST, CHECK_COMBO);
    for (auto text : {L"Quick (samples)", L"Normal (digests)", L"Full (decode + compare)"})
        SendMessageW(check_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text));
    SendMessageW(check_combo, CB_SETCURSEL, 0, 0);
    delete_check = create_control(L"BUTTON", L"Delete source after check",
                                  WS_TABSTOP | BS_AUTOCHECKBOX, DELETE_CHECK);
    SendMessageW(delete_check, BM_SETCHECK, BST_CHECKED, 0);
    delete_combo = create_control(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST, DELETE_COMBO);
    SendMessageW(delete_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"After batch"));
    SendMessageW(delete_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"After each file"));
    SendMessageW(delete_combo, CB_SETCURSEL, 0, 0);
    threads_edit = create_control(L"EDIT", L"0", WS_TABSTOP | WS_BORDER | ES_NUMBER, THREADS_EDIT);
    jobs_edit = create_control(L"EDIT", L"0", WS_TABSTOP | WS_BORDER | ES_NUMBER, JOBS_EDIT);
    profile_check =
        create_control(L"BUTTON", L"Profile log", WS_TABSTOP | BS_AUTOCHECKBOX, PROFILE_CHECK);
    dry_check = create_control(L"BUTTON", L"Preview only", WS_TABSTOP | BS_AUTOCHECKBOX, DRY_CHECK);
    start_button = create_control(L"BUTTON", L"Start", WS_TABSTOP | BS_DEFPUSHBUTTON, START_BUTTON);
    cancel_button = create_control(L"BUTTON", L"Cancel", WS_TABSTOP, CANCEL_BUTTON);
    save_button = create_control(L"BUTTON", L"Save log...", WS_TABSTOP, SAVE_BUTTON);
    status_label =
        create_control(L"STATIC", L"Ready. Choose a file or folder.", SS_LEFT, STATUS_LABEL);
    progress_bar = create_control(PROGRESS_CLASSW, L"", PBS_SMOOTH, PROGRESS_BAR);
    SendMessageW(progress_bar, PBM_SETRANGE32, 0, 1000);
    percent_label = create_control(L"STATIC", L"0.0%", SS_RIGHT | SS_CENTERIMAGE, PERCENT_LABEL);
    auto_close_check = create_control(L"BUTTON", L"Close on success",
                                      WS_TABSTOP | BS_AUTOCHECKBOX, AUTO_CLOSE_CHECK);
    SendMessageW(auto_close_check, BM_SETCHECK, BST_CHECKED, 0);
    log_edit = create_control(L"EDIT", L"",
                              WS_TABSTOP | WS_BORDER | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE |
                                  ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_READONLY,
                              LOG_EDIT);
    SendMessageW(log_edit, EM_SETLIMITTEXT, LOG_LIMIT, 0);
    HWND install_button = create_control(L"BUTTON", L"Install menu", WS_TABSTOP, INSTALL_BUTTON);
    HWND remove_button = create_control(L"BUTTON", L"Remove menu", WS_TABSTOP, REMOVE_BUTTON);
    option_controls = {path_edit,     browse_button, operation_combo, check_combo,
                       delete_check,  delete_combo,  threads_edit,    jobs_edit,
                       profile_check, dry_check,     install_button,  remove_button, auto_close_check};
    // Static labels use dedicated high identifiers and never trigger job commands.
    create_control(L"STATIC", L"Operation", SS_LEFT, 201);
    create_control(L"STATIC", L"Existing-pair checks", SS_LEFT, 202);
    create_control(L"STATIC", L"Threads", SS_LEFT, 203);
    create_control(L"STATIC", L"File jobs", SS_LEFT, 204);
    create_control(L"STATIC", L"0 = auto", SS_LEFT, 205);
    set_running(false);
    DragAcceptFiles(window, TRUE);
}


// Lay out resizable controls in design units; the log receives spare height.
void GuiApplication::layout_controls() {
    RECT client{};
    GetClientRect(window, &client);
    int width = MulDiv(client.right, 96, static_cast<int>(dpi));
    int height = MulDiv(client.bottom, 96, static_cast<int>(dpi));
    auto move = [&](HWND control, int x, int y, int w, int h) {
        MoveWindow(control, scaled(x), scaled(y), scaled(w), scaled(h), TRUE);
    };
    move(path_edit, 12, 12, width - 136, 26);
    move(GetDlgItem(window, BROWSE_BUTTON), width - 112, 12, 100, 26);
    move(GetDlgItem(window, 201), 12, 46, 230, 18);
    move(GetDlgItem(window, 202), 254, 46, width - 266, 18);
    move(operation_combo, 12, 64, 230, 180);
    move(check_combo, 254, 64, width - 266, 180);
    move(delete_check, 12, 100, 208, 24);
    move(delete_combo, 232, 100, width - 244, 180);
    move(GetDlgItem(window, 203), 12, 136, 58, 20);
    move(threads_edit, 76, 132, 40, 25);
    move(GetDlgItem(window, 204), 128, 136, 58, 20);
    move(jobs_edit, 192, 132, 40, 25);
    move(profile_check, 248, 132, 110, 25);
    move(GetDlgItem(window, 205), width - 82, 136, 70, 20);
    move(dry_check, 12, 168, 112, 26);
    move(save_button, 136, 168, 80, 26);
    move(GetDlgItem(window, INSTALL_BUTTON), width - 228, 168, 108, 26);
    move(GetDlgItem(window, REMOVE_BUTTON), width - 108, 168, 96, 26);
    move(status_label, 12, 204, width - 24, 20);
    move(progress_bar, 12, 232, width - 92, 12);
    move(percent_label, width - 74, 227, 62, 20);
    move(log_edit, 12, 252, width - 24, std::max(0, height - 300));
    move(auto_close_check, 12, height - 38, 172, 26);
    move(start_button, width - 184, height - 38, 80, 26);
    move(cancel_button, width - 96, height - 38, 84, 26);
}


// Recreate the common font after a DPI change.
void GuiApplication::update_font() {
    // Pick the closest embedded icon sizes for the current monitor rather than scaling a stock icon.
    auto large_icon = static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(ASTROZIP_ICON_ID), IMAGE_ICON,
        GetSystemMetricsForDpi(SM_CXICON, dpi), GetSystemMetricsForDpi(SM_CYICON, dpi), LR_SHARED));
    auto small_icon = static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(ASTROZIP_ICON_ID), IMAGE_ICON,
        GetSystemMetricsForDpi(SM_CXSMICON, dpi), GetSystemMetricsForDpi(SM_CYSMICON, dpi), LR_SHARED));
    require_windows(large_icon && small_icon, "Load application icons");
    SendMessageW(window, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(large_icon));
    SendMessageW(window, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(small_icon));
    HFONT next = CreateFontW(-scaled(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH, L"Segoe UI");
    require_windows(next != nullptr, "CreateFontW");
    EnumChildWindows(
        window,
        [](HWND control, LPARAM data) -> BOOL {
            SendMessageW(control, WM_SETFONT, static_cast<WPARAM>(data), TRUE);
            return TRUE;
        },
        reinterpret_cast<LPARAM>(next));
    if (font)
        DeleteObject(font);
    font = next;
}


// Bound the visible log so large recursive jobs do not exhaust GUI memory.
void GuiApplication::append_log(std::wstring_view text) {
    int length = GetWindowTextLengthW(log_edit);
    if (length + static_cast<int>(text.size()) > LOG_LIMIT - 8192) {
        SendMessageW(log_edit, EM_SETSEL, 0, LOG_LIMIT / 4);
        SendMessageW(log_edit, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(L""));
    }
    SendMessageW(log_edit, EM_SETSEL, static_cast<WPARAM>(-1), static_cast<LPARAM>(-1));
    std::wstring copy(text);
    SendMessageW(log_edit, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(copy.c_str()));
    SendMessageW(log_edit, EM_SCROLLCARET, 0, 0);
}


// Select either a file or a directory in one native shell tree without a mode switch.
void GuiApplication::browse_path() {
    BROWSEINFOW options{};
    options.hwndOwner = window;
    options.lpszTitle = L"Select a file or a folder. Folders are processed recursively.";
    // Include files as selectable items; RETURNONLYFSDIRS would disable file selection.
    options.ulFlags = BIF_USENEWUI | BIF_BROWSEINCLUDEFILES;
    PIDLIST_ABSOLUTE selected_id = SHBrowseForFolderW(&options);
    if (!selected_id)
        return;
    IShellItem *item = nullptr;
    HRESULT result = SHCreateItemFromIDList(selected_id, IID_PPV_ARGS(&item));
    CoTaskMemFree(selected_id);
    if (FAILED(result))
        throw std::runtime_error("Cannot read the selected item");
    PWSTR selected_path = nullptr;
    result = item->GetDisplayName(SIGDN_FILESYSPATH, &selected_path);
    item->Release();
    if (FAILED(result))
        throw std::runtime_error("Choose a file or directory on the filesystem.");
    std::filesystem::path selected(selected_path);
    CoTaskMemFree(selected_path);
    if (!std::filesystem::is_regular_file(selected) && !std::filesystem::is_directory(selected))
        throw std::runtime_error("Choose an existing regular file or directory.");
    SetWindowTextW(path_edit, selected.c_str());
    if (std::filesystem::is_regular_file(selected) &&
        SendMessageW(operation_combo, CB_GETCURSEL, 0, 0) < 2)
        SendMessageW(operation_combo, CB_SETCURSEL,
                     _wcsicmp(selected.extension().c_str(), L".az") == 0 ? 1 : 0, 0);
    update_operation_controls();
}


// Disable mutable options during work; never allow a second overlapping child in this window.
void GuiApplication::set_running(bool value) {
    running = value;
    for (HWND control : option_controls)
        EnableWindow(control, !value);
    if (!value)
        update_operation_controls();
    EnableWindow(start_button, !value);
    EnableWindow(cancel_button, value && !cancel_requested);
    EnableWindow(save_button, !value);
}


// Make cleanup explicit and require full byte comparison regardless of the conversion defaults.
void GuiApplication::update_operation_controls() {
    bool cleanup = SendMessageW(operation_combo, CB_GETCURSEL, 0, 0) >= 2;
    if (cleanup)
        SendMessageW(check_combo, CB_SETCURSEL, 2, 0);
    EnableWindow(check_combo, !cleanup);
    EnableWindow(delete_check, !cleanup);
    EnableWindow(delete_combo,
                 !cleanup && SendMessageW(delete_check, BM_GETCHECK, 0, 0) == BST_CHECKED);
    EnableWindow(jobs_edit, !cleanup);
    EnableWindow(auto_close_check, TRUE);
    if (cleanup)
        SetWindowTextW(status_label,
                       L"Cleanup: full pair check; unmatched files stay. Review the final log.");
    else
        SetWindowTextW(status_label, L"Ready. Choose a file or folder.");
}


// Validate numeric options without allowing a GUI field to inject command-line arguments.
unsigned GuiApplication::read_limit(HWND control, unsigned maximum, const char *name) {
    auto value = gui_window_text(control);
    if (value.empty() || value.size() > 5 ||
        !std::all_of(value.begin(), value.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; }))
        throw std::runtime_error(std::string("Invalid ") + name);
    unsigned number = static_cast<unsigned>(std::stoul(value));
    if (number > maximum)
        throw std::runtime_error(std::string(name) + " exceeds " + std::to_string(maximum));
    return number;
}


// Launch a pinned adjacent executable with a narrowly scoped inheritable handle list.
void GuiApplication::start_job(bool explicit_auto_start) {
    if (running)
        return;
    auto path = gui_window_text(path_edit);
    if (path.empty())
        throw std::runtime_error("Choose an existing source file or folder first.");
    auto source = std::filesystem::absolute(std::filesystem::path(path));
    if (!std::filesystem::exists(source))
        throw std::runtime_error("The source path does not exist.");
    auto executable = gui_executable_path().parent_path() / L"astrozip.exe";
    if (!std::filesystem::is_regular_file(executable))
        throw std::runtime_error("Place astrozip.exe (1.4.0 or newer) next to astrozip_gui.exe.");
    unsigned threads = read_limit(threads_edit, 1024, "thread count");
    auto operation = SendMessageW(operation_combo, CB_GETCURSEL, 0, 0);
    if (operation < 0 || operation > 3)
        throw std::runtime_error("Choose an operation.");
    bool cleanup = operation >= 2;
    unsigned jobs = cleanup ? 0 : read_limit(jobs_edit, 64, "file job count");
    bool decompress = operation == 1;
    bool deleting = SendMessageW(delete_check, BM_GETCHECK, 0, 0) == BST_CHECKED;
    bool dry = SendMessageW(dry_check, BM_GETCHECK, 0, 0) == BST_CHECKED;
    if (!cleanup && deleting && !dry && !explicit_auto_start) {
        auto prompt = decompress
                          ? L"After successful conversion, delete the source .az archives?"
                          : L"After successful conversion, delete the original source files?";
        if (MessageBoxW(window, prompt, L"AstroZip - source deletion",
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
            return;
    }
    GUID guid{};
    require_windows(SUCCEEDED(CoCreateGuid(&guid)), "CoCreateGuid");
    wchar_t guid_text[64]{};
    require_windows(StringFromGUID2(guid, guid_text, 64) > 0, "StringFromGUID2");
    std::wstring event_name = L"Local\\AstroZip.GUI." + std::wstring(guid_text);
    WinHandle next_cancel(CreateEventW(nullptr, TRUE, FALSE, event_name.c_str()));
    require_windows(static_cast<bool>(next_cancel), "CreateEventW");
    WinHandle next_cleanup_log;
    std::wstring next_cleanup_path;
    if (cleanup) {
        auto report_path = std::filesystem::temp_directory_path() /
                    (L"AstroZip-cleanup-" + std::wstring(guid_text) + L".log");
        next_cleanup_path = report_path.wstring();
        next_cleanup_log.reset(CreateFileW(report_path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                           CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
        require_windows(static_cast<bool>(next_cleanup_log), "Create complete cleanup log");
    }
    static constexpr const wchar_t *OPERATIONS[] = {
        L" -c", L" -d", L" --clean=compressed", L" --clean=original"};
    std::wstring command = quote_windows_argument(executable.wstring()) + L" " +
                           quote_windows_argument(source.wstring()) +
                           OPERATIONS[operation];
    if (!cleanup)
        command += deleting
                       ? (SendMessageW(delete_combo, CB_GETCURSEL, 0, 0) == 1
                              ? L" --delete=immediate" : L" --delete=deferred")
                       : L" --keep";
    // The fixed check labels map to the established CLI verification levels.
    static constexpr const wchar_t *CHECK_OPTIONS[] = {L" --check=quick", L" --check=normal",
                                                       L" --check=full"};
    auto check_index = SendMessageW(check_combo, CB_GETCURSEL, 0, 0);
    if (check_index < 0 || check_index > 2)
        throw std::runtime_error("Choose a verification level.");
    command += cleanup ? L" --check=full" : CHECK_OPTIONS[check_index];
    if (threads)
        command += L" --threads=" + std::to_wstring(threads);
    if (jobs && !cleanup)
        command += L" --file-jobs=" + std::to_wstring(jobs);
    if (dry)
        command += L" --dry-run";
    if (SendMessageW(profile_check, BM_GETCHECK, 0, 0) == BST_CHECKED)
        command += L" --profile";
    command += L" --progress=1 " + quote_windows_argument(L"--gui-cancel-event=" + event_name);
    if (command.size() >= 32760)
        throw std::runtime_error("The command line is too long.");

    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE raw_read = nullptr, raw_write = nullptr;
    require_windows(CreatePipe(&raw_read, &raw_write, &security, 0) != FALSE, "CreatePipe output");
    WinHandle next_output(raw_read), child_output(raw_write);
    require_windows(SetHandleInformation(next_output.get(), HANDLE_FLAG_INHERIT, 0) != FALSE,
                    "SetHandleInformation output");
    require_windows(CreatePipe(&raw_read, &raw_write, &security, 0) != FALSE, "CreatePipe input");
    WinHandle child_input(raw_read), next_input(raw_write);
    require_windows(SetHandleInformation(next_input.get(), HANDLE_FLAG_INHERIT, 0) != FALSE,
                    "SetHandleInformation input");
    SIZE_T attribute_bytes = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attribute_bytes);
    std::vector<unsigned char> attribute_storage(attribute_bytes);
    auto attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attribute_storage.data());
    require_windows(InitializeProcThreadAttributeList(attributes, 1, 0, &attribute_bytes) != FALSE,
                    "InitializeProcThreadAttributeList");
    HANDLE inherited[] = {child_input.get(), child_output.get()};
    if (!UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited,
                                   sizeof(inherited), nullptr, nullptr)) {
        DeleteProcThreadAttributeList(attributes);
        throw std::runtime_error("Cannot restrict inherited handles");
    }
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = child_input.get();
    startup.StartupInfo.hStdOutput = child_output.get();
    startup.StartupInfo.hStdError = child_output.get();
    startup.lpAttributeList = attributes;
    PROCESS_INFORMATION launched{};
    BOOL success =
        CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, TRUE,
                       CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr,
                       executable.parent_path().c_str(), &startup.StartupInfo, &launched);
    DWORD launch_error = success ? ERROR_SUCCESS : GetLastError();
    DeleteProcThreadAttributeList(attributes);
    SetLastError(launch_error);
    require_windows(success != FALSE, "CreateProcessW");
    CloseHandle(launched.hThread);
    process.reset(launched.hProcess);
    input_write = std::move(next_input);
    output_read = std::move(next_output);
    cancel_event = std::move(next_cancel);
    pending_utf8.clear();
    pending_line.clear();
    cancel_requested = false;
    close_when_done = false;
    cleanup_log = std::move(next_cleanup_log);
    cleanup_log_path = std::move(next_cleanup_path);
    cleanup_run = cleanup;
    cleanup_summary = {};
    close_after_success = !dry &&
                          SendMessageW(auto_close_check, BM_GETCHECK, 0, 0) == BST_CHECKED;
    result_reported = false;
    completed_files = total_files = 0;
    SetWindowTextW(log_edit, L"");
    append_log(cleanup ? L"AstroZip verified cleanup: FULL pair comparison required.\r\n"
                       : L"AstroZip GUI 1.4.0-dev\r\nStarting conversion. Sources follow the "
                         L"selected deletion policy.\r\n");
    if (cleanup)
        append_log(L"Complete cleanup log: " + cleanup_log_path + L"\r\n");
    SetWindowTextW(status_label, L"Scanning / checking inputs...");
    set_progress(true);
    started = std::chrono::steady_clock::now();
    set_running(true);
}


// Switch progress styles explicitly: PBM_SETPOS is ignored while PBS_MARQUEE remains set.
void GuiApplication::set_progress(bool indeterminate, unsigned tenths) {
    tenths = std::min(tenths, 1000U);
    SendMessageW(progress_bar, PBM_SETMARQUEE, FALSE, 0);
    LONG_PTR style = GetWindowLongPtrW(progress_bar, GWL_STYLE);
    style = indeterminate ? style | PBS_MARQUEE : style & ~static_cast<LONG_PTR>(PBS_MARQUEE);
    SetWindowLongPtrW(progress_bar, GWL_STYLE, style);
    SendMessageW(progress_bar, PBM_SETRANGE32, 0, 1000);
    SendMessageW(progress_bar, PBM_SETPOS, tenths, 0);
    if (indeterminate) {
        SetWindowTextW(percent_label, L"...");
        SendMessageW(progress_bar, PBM_SETMARQUEE, TRUE, 40);
    } else {
        auto label = std::to_wstring(tenths / 10) + L"." + std::to_wstring(tenths % 10) + L"%";
        SetWindowTextW(percent_label, label.c_str());
    }
    InvalidateRect(progress_bar, nullptr, FALSE);
}


// Interpret completed-file counts, not elapsed service times or an estimated byte-based ETA.
void GuiApplication::process_line(const std::string &line) {
    if (cleanup_run)
        cleanup_summary.observe(line);
    if (line.starts_with("Tasks:")) {
        std::istringstream values(line.substr(6));
        values >> total_files;
        set_progress(!total_files, 0);
    } else {
        std::istringstream values(line);
        unsigned long long done = 0, total = 0;
        char slash = 0;
        if ((values >> done >> slash >> total) && slash == '/' && total && done <= total) {
            completed_files = std::max(completed_files, done);
            total_files = total;
            set_progress(false, static_cast<unsigned>(1000.0 * static_cast<double>(completed_files) /
                                                       static_cast<double>(total)));
        }
    }
}


// Show one serialized CLI prompt and send only an explicit Yes or No response.
void GuiApplication::answer_prompt(const std::string &question) {
    if (cancel_requested) {
        DWORD written = 0;
        WriteFile(input_write.get(), "n\n", 2, &written, nullptr);
        return;
    }
    prompt_active = true;
    int answer =
        MessageBoxW(window, gui_widen(question).c_str(), L"AstroZip - confirmation required",
                    MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2);
    prompt_active = false;
    DWORD written = 0;
    const char *response = answer == IDYES && !cancel_requested ? "y\n" : "n\n";
    require_windows(WriteFile(input_write.get(), response, 2, &written, nullptr) && written == 2,
                    "WriteFile confirmation");
    append_log(answer == IDYES ? L"\r\n[Answer: Yes]\r\n" : L"\r\n[Answer: No]\r\n");
}


// Preserve UTF-8 across arbitrary pipe chunks and handle prompts that lack a trailing newline.
void GuiApplication::receive_output(std::string_view bytes, bool final) {
    if (cleanup_log && !bytes.empty()) {
        DWORD written = 0;
        if (!WriteFile(cleanup_log.get(), bytes.data(), static_cast<DWORD>(bytes.size()),
                       &written, nullptr) || written != bytes.size()) {
            cleanup_log.reset();
            cleanup_log_path.clear();
            append_log(L"\r\nERROR: complete cleanup log could not be written. "
                       L"Cancelling; inspect the visible log.\r\n");
            request_cancel();
        }
    }
    pending_utf8.append(bytes);
    size_t count = final ? pending_utf8.size() : gui_utf8_prefix(pending_utf8);
    if (count) {
        auto decoded = gui_widen(std::string_view(pending_utf8).substr(0, count));
        std::wstring display;
        for (wchar_t value : decoded) {
            if (value == L'\r')
                continue;
            if (value == L'\n')
                display += L'\r';
            display += value;
        }
        append_log(display);
        pending_utf8.erase(0, count);
    }
    pending_line.append(bytes);
    size_t newline = 0;
    while ((newline = pending_line.find('\n')) != std::string::npos) {
        process_line(pending_line.substr(0, newline));
        pending_line.erase(0, newline + 1);
    }
    // This exact suffix is emitted by the core's existing confirmation function.
    if (pending_line.ends_with(" [y/N] ")) {
        auto question = std::exchange(pending_line, {});
        answer_prompt(question);
    }
    if (pending_line.size() > 65536)
        pending_line.erase(0, pending_line.size() - 32768);
}


// Read only available pipe data, bounded per timer tick, then finalize a completed child.
void GuiApplication::poll_job() {
    if (!running || polling)
        return;
    polling = true;
    try {
        DWORD available = 0, consumed = 0;
        while (consumed < PIPE_TICK_LIMIT &&
               PeekNamedPipe(output_read.get(), nullptr, 0, nullptr, &available, nullptr) &&
               available) {
            char buffer[4096];
            DWORD bytes = 0;
            DWORD wanted = std::min<DWORD>(available, sizeof(buffer));
            if (!ReadFile(output_read.get(), buffer, wanted, &bytes, nullptr) || !bytes)
                break;
            consumed += bytes;
            receive_output(std::string_view(buffer, bytes));
        }
        double seconds =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        std::wostringstream status;
        status << (cancel_requested ? L"Cancelling safely... " : L"Working... ");
        if (total_files)
            status << completed_files << L" / " << total_files << L" files; ";
        status << static_cast<unsigned long long>(seconds) << L" s elapsed";
        SetWindowTextW(status_label, status.str().c_str());
        if (WaitForSingleObject(process.get(), 0) == WAIT_OBJECT_0) {
            available = 0;
            if (PeekNamedPipe(output_read.get(), nullptr, 0, nullptr, &available, nullptr) &&
                available) {
                polling = false;
                return;
            }
            DWORD code = 7;
            require_windows(GetExitCodeProcess(process.get(), &code) != FALSE,
                            "GetExitCodeProcess");
            receive_output({}, true);
            cleanup_log.reset();
            process.reset();
            input_write.reset();
            output_read.reset();
            cancel_event.reset();
            unsigned progress = code == 0 ? 1000U : total_files
                ? static_cast<unsigned>(1000.0 * static_cast<double>(completed_files) /
                                         static_cast<double>(total_files)) : 0U;
            set_progress(false, progress);
            std::wstring finish = code == 0   ? L"Completed successfully"
                                  : code == 2 ? L"Cancelled / declined"
                                              : L"Failed - inspect the log";
            finish += L"; exit code " + std::to_wstring(code) + L"; elapsed " +
                      std::to_wstring(static_cast<unsigned long long>(seconds)) + L" s";
            if (cleanup_run && code == 0 && !cleanup_summary.can_close()) {
                finish += cleanup_summary.has_count && cleanup_summary.ended
                    ? L"; retained / unprocessed: " + std::to_wstring(cleanup_summary.retained)
                    : L"; cleanup report incomplete - review the log";
            }
            SetWindowTextW(status_label, finish.c_str());
            append_log(L"\r\n" + finish + L"\r\n");
            set_running(false);
            // Restoring cleanup controls must not replace the actual completion result.
            SetWindowTextW(status_label, finish.c_str());
            if (!cleanup_log_path.empty())
                append_log(L"\r\nComplete cleanup log (all retained paths): " +
                           cleanup_log_path + L"\r\n");
            bool complete = !cleanup_run || cleanup_summary.can_close();
            if (close_when_done || (code == 0 && close_after_success && !cancel_requested && complete))
                DestroyWindow(window);
        }
    } catch (...) {
        polling = false;
        throw;
    }
    polling = false;
}


// Ask the CLI to stop at its normal cancellation checkpoints; do not force-kill it.
void GuiApplication::request_cancel() {
    if (!running || cancel_requested)
        return;
    require_windows(SetEvent(cancel_event.get()) != FALSE, "SetEvent cancellation");
    cancel_requested = true;
    EnableWindow(cancel_button, FALSE);
    append_log(L"\r\n[Cancellation requested; waiting for the core to finish cleanup.]\r\n");
    SetWindowTextW(status_label,
                   L"Cancelling safely; an active codec or disk operation may need to finish.");
}


// Save the currently visible bounded log, rather than silently overwriting an existing report.
void GuiApplication::save_log() {
    wchar_t filename[32768] = L"astrozip-gui.log";
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = window;
    dialog.lpstrFilter = L"Log files\0*.log\0All files\0*.*\0";
    dialog.lpstrFile = filename;
    dialog.nMaxFile = 32768;
    dialog.lpstrDefExt = L"log";
    dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetSaveFileNameW(&dialog))
        return;
    auto value = gui_window_text(log_edit);
    int size = WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
                                   nullptr, 0, nullptr, nullptr);
    std::string bytes(static_cast<size_t>(size), '\0');
    if (size)
        require_windows(WideCharToMultiByte(CP_UTF8, 0, value.data(),
                                            static_cast<int>(value.size()), bytes.data(), size,
                                            nullptr, nullptr) == size,
                        "WideCharToMultiByte");
    std::ofstream output(std::filesystem::path(filename), std::ios::binary | std::ios::trunc);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    output.close();
    if (!output)
        throw std::runtime_error("Cannot save the log file.");
}


// Install only explicit user-requested per-user menu entries.
void GuiApplication::change_shell_menu(bool install) {
    auto directory = gui_executable_path().parent_path();
    auto script = directory / L"install_shell.ps1";
    if (!std::filesystem::is_regular_file(script))
        throw std::runtime_error("install_shell.ps1 is missing beside the GUI executable.");
    std::vector<wchar_t> system_path(32768);
    UINT length = GetSystemDirectoryW(system_path.data(), static_cast<UINT>(system_path.size()));
    require_windows(length && length < system_path.size(), "GetSystemDirectoryW");
    auto powershell =
        std::filesystem::path(system_path.data()) / L"WindowsPowerShell\\v1.0\\powershell.exe";
    auto arguments = L"-NoLogo -NoProfile -ExecutionPolicy Bypass -NoExit -File " +
                     quote_windows_argument(script.wstring()) + L" -app_dir " +
                     quote_windows_argument(directory.wstring()) +
                     (install ? L" -mode Install" : L" -mode Remove");
    SHELLEXECUTEINFOW execution{};
    execution.cbSize = sizeof(execution);
    execution.fMask = SEE_MASK_NOCLOSEPROCESS;
    execution.hwnd = window;
    execution.lpFile = powershell.c_str();
    execution.lpParameters = arguments.c_str();
    execution.nShow = SW_SHOWNORMAL;
    require_windows(ShellExecuteExW(&execution) != FALSE, "Start menu installer");
    if (execution.hProcess)
        CloseHandle(execution.hProcess);
    // Release package identity before the installer replaces or removes its registration.
    DestroyWindow(window);
}


// Dispatch user interaction and timer events without letting exceptions escape a window callback.
LRESULT GuiApplication::handle_message(UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_CREATE:
            dpi = GetDpiForWindow(window);
            create_controls();
            SetTimer(window, POLL_TIMER, 100, nullptr);
            return 0;
        case WM_SIZE:
            if (path_edit)
                layout_controls();
            return 0;
        case WM_GETMINMAXINFO: {
            auto info = reinterpret_cast<MINMAXINFO *>(lparam);
            MONITORINFO monitor{};
            monitor.cbSize = sizeof(monitor);
            GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor);
            info->ptMinTrackSize = {
                std::min<LONG>(scaled(460), monitor.rcWork.right - monitor.rcWork.left),
                std::min<LONG>(scaled(390), monitor.rcWork.bottom - monitor.rcWork.top)};
            return 0;
        }
        case WM_APP + 1:
            if (auto_start) {
                auto_start = false;
                start_job(true);
            }
            return 0;
        case WM_DPICHANGED: {
            dpi = HIWORD(wparam);
            update_font();
            auto bounds = reinterpret_cast<RECT *>(lparam);
            SetWindowPos(window, nullptr, bounds->left, bounds->top, bounds->right - bounds->left,
                         bounds->bottom - bounds->top, SWP_NOACTIVATE | SWP_NOZORDER);
            layout_controls();
            return 0;
        }
        case WM_COMMAND:
            switch (LOWORD(wparam)) {
                case BROWSE_BUTTON:
                    if (!running)
                        browse_path();
                    break;
                case START_BUTTON:
                    start_job();
                    break;
                case CANCEL_BUTTON:
                    request_cancel();
                    break;
                case SAVE_BUTTON:
                    if (!running)
                        save_log();
                    break;
                case INSTALL_BUTTON:
                    if (!running)
                        change_shell_menu(true);
                    break;
                case REMOVE_BUTTON:
                    if (!running)
                        change_shell_menu(false);
                    break;
                case OPERATION_COMBO:
                    if (!running && HIWORD(wparam) == CBN_SELCHANGE)
                        update_operation_controls();
                    break;
                case DELETE_CHECK:
                    if (!running)
                        EnableWindow(delete_combo,
                                     SendMessageW(delete_check, BM_GETCHECK, 0, 0) == BST_CHECKED);
                    break;
            }
            return 0;
        case WM_DROPFILES: {
            auto drop = reinterpret_cast<HDROP>(wparam);
            UINT count = DragQueryFileW(drop, 0xffffffffu, nullptr, 0);
            if (!running && count == 1) {
                UINT size = DragQueryFileW(drop, 0, nullptr, 0);
                std::wstring path(static_cast<size_t>(size) + 1, L'\0');
                DragQueryFileW(drop, 0, path.data(), size + 1);
                path.resize(size);
                SetWindowTextW(path_edit, path.c_str());
                auto extension = std::filesystem::path(path).extension().wstring();
                if (SendMessageW(operation_combo, CB_GETCURSEL, 0, 0) < 2)
                    SendMessageW(operation_combo, CB_SETCURSEL,
                                 _wcsicmp(extension.c_str(), L".az") == 0 ? 1 : 0, 0);
                update_operation_controls();
            }
            DragFinish(drop);
            if (!running && count != 1)
                MessageBoxW(window,
                            L"Drop one file or one folder. A folder is processed recursively.",
                            L"AstroZip", MB_OK | MB_ICONINFORMATION);
            return 0;
        }
        case WM_TIMER:
            if (wparam == POLL_TIMER)
                poll_job();
            return 0;
        case WM_CLOSE:
            if (running) {
                if (prompt_active || cancel_requested)
                    return 0;
                if (MessageBoxW(window, L"Cancel the active job and close after cleanup?",
                                L"AstroZip", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) {
                    close_when_done = true;
                    request_cancel();
                }
                return 0;
            }
            DestroyWindow(window);
            return 0;
        case WM_DESTROY:
            KillTimer(window, POLL_TIMER);
            DragAcceptFiles(window, FALSE);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}


// Associate this C++ instance with its native window and display recoverable failures.
LRESULT CALLBACK GuiApplication::window_proc(HWND handle, UINT message, WPARAM wparam,
                                             LPARAM lparam) {
    auto app = reinterpret_cast<GuiApplication *>(GetWindowLongPtrW(handle, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        app = static_cast<GuiApplication *>(
            reinterpret_cast<CREATESTRUCTW *>(lparam)->lpCreateParams);
        app->window = handle;
        SetWindowLongPtrW(handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
    }
    if (!app)
        return DefWindowProcW(handle, message, wparam, lparam);
    try {
        return app->handle_message(message, wparam, lparam);
    } catch (const std::exception &error) {
        if (app->running && message == WM_TIMER) {
            // Stop new processing on UI/pipe errors; keep the process alive for orderly cleanup.
            if (!app->cancel_requested) {
                SetEvent(app->cancel_event.get());
                app->cancel_requested = true;
                app->input_write.reset();
            }
            if (app->result_reported)
                return 0;
            app->result_reported = true;
        }
        MessageBoxW(handle, gui_widen(error.what()).c_str(), L"AstroZip - error",
                    MB_OK | MB_ICONERROR);
        return message == WM_CREATE ? -1 : 0;
    }
}


// Register and display the application window, then run its dialog-aware message loop.
int GuiApplication::run(int show_command) {
    WNDCLASSEXW type{};
    type.cbSize = sizeof(type);
    type.lpfnWndProc = window_proc;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(ASTROZIP_ICON_ID));
    type.hIconSm = type.hIcon;
    type.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    type.lpszClassName = L"AstroZip.Gui.1";
    require_windows(RegisterClassExW(&type) != 0, "RegisterClassExW");
    // Size the client in logical units, then fit the scaled outer window to the work area.
    POINT cursor{};
    GetCursorPos(&cursor);
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTOPRIMARY), &monitor);
    dpi = GetDpiForSystem();
    auto fitted_bounds = [&]() {
        RECT outer{0, 0, scaled(460), scaled(380)};
        AdjustWindowRectExForDpi(&outer, WS_OVERLAPPEDWINDOW, FALSE, WS_EX_ACCEPTFILES, dpi);
        LONG width = std::min(outer.right - outer.left, monitor.rcWork.right - monitor.rcWork.left);
        LONG height =
            std::min(outer.bottom - outer.top, monitor.rcWork.bottom - monitor.rcWork.top);
        LONG left = monitor.rcWork.left + (monitor.rcWork.right - monitor.rcWork.left - width) / 2;
        LONG top = monitor.rcWork.top + (monitor.rcWork.bottom - monitor.rcWork.top - height) / 2;
        return RECT{left, top, left + width, top + height};
    };
    auto bounds = fitted_bounds();
    window =
        CreateWindowExW(WS_EX_ACCEPTFILES, type.lpszClassName, L"AstroZip 1.4.0-dev",
                        WS_OVERLAPPEDWINDOW, bounds.left, bounds.top, bounds.right - bounds.left,
                        bounds.bottom - bounds.top, nullptr, nullptr, instance, this);
    require_windows(window != nullptr, "CreateWindowExW");
    // Refit using the actual target monitor's DPI, which can differ from the system DPI.
    dpi = GetDpiForWindow(window);
    bounds = fitted_bounds();
    SetWindowPos(window, nullptr, bounds.left, bounds.top, bounds.right - bounds.left,
                 bounds.bottom - bounds.top, SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow(window, show_command);
    UpdateWindow(window);
    if (auto_start)
        PostMessageW(window, WM_APP + 1, 0, 0);
    MSG message{};
    BOOL result = 0;
    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        if (!IsDialogMessageW(window, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    require_windows(result != -1, "GetMessageW");
    return static_cast<int>(message.wParam);
}
