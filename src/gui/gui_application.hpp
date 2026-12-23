#pragma once
#include "gui_utilities.hpp"
#include "win_handle.hpp"
#include "gui_cleanup_summary.hpp"
#include <chrono>
#include <commctrl.h>


// Present one conversion job and bridge its prompts, output and cooperative cancellation.
class GuiApplication {
    // Private control identifiers used only by this window's command dispatcher.
    enum ControlId {
        PATH_EDIT = 101,
        BROWSE_BUTTON,
        OPERATION_COMBO = 104,
        CHECK_COMBO,
        DELETE_CHECK,
        DELETE_COMBO,
        THREADS_EDIT,
        JOBS_EDIT,
        PROFILE_CHECK,
        DRY_CHECK,
        START_BUTTON,
        CANCEL_BUTTON,
        SAVE_BUTTON,
        INSTALL_BUTTON,
        REMOVE_BUTTON,
        LOG_EDIT,
        STATUS_LABEL,
        PROGRESS_BAR,
        PERCENT_LABEL,
        AUTO_CLOSE_CHECK
    };
    // Timer identity and bounded per-tick pipe/log sizes keep the UI responsive.
    static constexpr UINT_PTR POLL_TIMER = 1;
    static constexpr DWORD PIPE_TICK_LIMIT = 65536;
    static constexpr int LOG_LIMIT = 1024 * 1024;

    HINSTANCE instance = nullptr;
    HWND window = nullptr;
    HWND path_edit = nullptr, operation_combo = nullptr, check_combo = nullptr;
    HWND delete_check = nullptr, delete_combo = nullptr, threads_edit = nullptr,
         jobs_edit = nullptr;
    HWND profile_check = nullptr, dry_check = nullptr, start_button = nullptr,
         cancel_button = nullptr;
    HWND save_button = nullptr, log_edit = nullptr, status_label = nullptr, progress_bar = nullptr;
    HWND percent_label = nullptr, auto_close_check = nullptr;
    HFONT font = nullptr;
    UINT dpi = 96;
    std::vector<HWND> option_controls;
    WinHandle process, input_write, output_read, cancel_event, cleanup_log;
    std::wstring cleanup_log_path;
    std::string pending_utf8, pending_line;
    std::wstring initial_path;
    unsigned operation_initial = 0;
    bool running = false, cancel_requested = false;
    bool auto_start = false;
    bool cleanup_run = false;
    GuiCleanupSummary cleanup_summary;
    bool close_after_success = false;
    bool close_when_done = false, prompt_active = false, polling = false, result_reported = false;
    unsigned long long completed_files = 0, total_files = 0;
    std::chrono::steady_clock::time_point started;

    // Translate client coordinates into pixels for the current monitor.
    int scaled(int value) const;
    // Create a Unicode child and apply the common font and identifier.
    HWND create_control(const wchar_t *kind, const wchar_t *text, DWORD style, int id = 0);
    // Initialize all options, log, progress and integration buttons.
    void create_controls();
    // Position controls without blocking work or changing job configuration.
    void layout_controls();
    // Apply a monitor-appropriate font to all child windows.
    void update_font();
    // Append bounded display text while retaining a useful tail of long runs.
    void append_log(std::wstring_view text);
    // Choose a source file or folder through the native shell dialog.
    void browse_path();
    // Lock options while a child is active, preserving access to cancellation.
    void set_running(bool value);
    // Force full checks and disable conversion-only options for explicit cleanup.
    void update_operation_controls();
    // Validate a user-entered numeric override, with zero meaning automatic.
    unsigned read_limit(HWND control, unsigned maximum, const char *name);
    // Start the adjacent CLI directly with redirected pipes and an explicit handle list.
    void start_job(bool explicit_auto_start = false);
    // Drain a bounded amount of child output and process completion.
    void poll_job();
    // Deliver decoded output to the log and parse complete progress/prompt records.
    void receive_output(std::string_view bytes, bool final = false);
    // Switch marquee/determinate modes and display completed-file percentage in tenths.
    void set_progress(bool indeterminate, unsigned tenths = 0);
    // Update file-count progress from the CLI's complete log lines.
    void process_line(const std::string &line);
    // Ask the actual CLI question without automatically approving deletion or conflicts.
    void answer_prompt(const std::string &question);
    // Signal cooperative cancellation and unblock a pending CLI question.
    void request_cancel();
    // Save the displayed log to a user-selected UTF-8 file.
    void save_log();
    // Add or remove current-user Explorer menu entries with visible feedback.
    void change_shell_menu(bool install);
    // Handle window commands while keeping exceptions inside the GUI boundary.
    LRESULT handle_message(UINT message, WPARAM wparam, LPARAM lparam);
    // Bind the window procedure to the application instance.
    static LRESULT CALLBACK window_proc(HWND handle, UINT message, WPARAM wparam, LPARAM lparam);

  public:
    // Store a source selected from Explorer without automatically starting deletion.
    GuiApplication(HINSTANCE value, std::wstring path = {}, unsigned operation = 0,
                   bool start = false);
    // Release font resources after the window and child process have finished.
    ~GuiApplication();
    // Run the native application message loop and return its exit status.
    int run(int show_command);
};
