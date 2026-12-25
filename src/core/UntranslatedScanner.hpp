#pragma once

namespace kp {

/// Scans active scenes, layers, popups, and overlays for any loaded English UI strings
/// that are not yet translated or present in <locale>.json, while excluding proper nouns.
class UntranslatedScanner {
public:
    static UntranslatedScanner& get();

    /// Starts the periodic background scan timer on the main thread scheduler.
    void start();

    /// Requests a debounced end-of-frame scan if untranslated logging is active.
    void requestScan();

    /// Immediately scans the active scene and overlay tree.
    void scanNow();

private:
    UntranslatedScanner() = default;

    bool m_started = false;
    bool m_scanQueued = false;
    bool m_scanning = false;
};

} // namespace kp
