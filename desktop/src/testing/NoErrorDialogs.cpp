// Linked into every test executable. A failing test must never open a window on the owner's desktop:
// in Debug builds MSVC's runtime shows a modal "Debug Error!" dialog for qFatal/abort/asserts, which blocks
// the test run until someone clicks it. This sends those reports to stderr instead (the CTest log).

#if defined(_MSC_VER)
#include <crtdbg.h>
#include <cstdlib>
#include <initializer_list>

namespace {

class NoErrorDialogs final {
public:
    NoErrorDialogs() {
        for ([[maybe_unused]] const int type : {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT}) {
            _CrtSetReportMode(type, _CRTDBG_MODE_FILE);
            _CrtSetReportFile(type, _CRTDBG_FILE_STDERR);
        }
        _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    }
};

// Constructed before main(), so it is in place before QApplication can fail.
const NoErrorDialogs installed;

} // namespace
#endif
