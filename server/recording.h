// MODEL: the lecture recording (e.g. on SCU Panopto) a session lines up
// with. Turns "seconds into the session" into "seconds into the video" and
// builds the link that opens the video at that moment. Plain C++ (no Qt, no
// networking), so all of the time maths is unit-tested.
//
//   video seconds = session seconds + offset
//   offset        = where the session starts in the video
//                 = session start time - recording start time
//
// Owner: Controller/Server layer (class + tests/test_recording.cpp).

#pragma once

#include <chrono>
#include <string>
#include <vector>

class Recording {
public:
    using Clock = std::chrono::system_clock;

    // Links open this many seconds BEFORE the moment, so the viewer hears
    // what led up to the confusion (R4).
    static constexpr long long kLeadInSeconds = 10;
    // Largest offset accepted either way: 24 hours (R3).
    static constexpr long long kMaxOffsetSeconds = 24 * 60 * 60;

    Recording();  // empty link, offset 0
    // viewerUrl: e.g. https://scu.hosted.panopto.com/Panopto/Pages/Viewer.aspx?id=...
    // offsetSeconds: where the session starts in the video (negative if the
    // session started before the recording did).
    Recording(std::string viewerUrl, long long offsetSeconds);

    const std::string& getViewerUrl() const;
    long long getOffsetSeconds() const;

    // Seconds into the video for a moment `sessionSeconds` into the session.
    // Can be negative (the moment is before the video starts).
    long long getVideoSeconds(long long sessionSeconds) const;

    // The link that opens the video kLeadInSeconds before that moment, never
    // below 0, e.g. "...Viewer.aspx?id=abc&start=744". An existing start=...
    // in the link is replaced, not repeated.
    std::string getLinkAt(long long sessionSeconds) const;

    // The player-only version of a Panopto viewer link, for showing the
    // video inside the app: ".../Pages/Viewer.aspx?id=X&start=N" becomes
    // ".../Pages/Embed.aspx?id=X&start=N&autoplay=true&offerviewer=false
    // &showtitle=false&showbrand=false&interactivity=none". The id, start
    // and any other parameters are kept; the embed options replace any
    // earlier values. A link that isn't a Viewer.aspx page comes back
    // unchanged. Stored links stay viewer links; this is only for display.
    static std::string toEmbedLink(const std::string& viewerLink);

    // ---- "Session starts at mm:ss in the video" (R3) ----
    // "1:23", "1:02:03", "83" or "-0:30" -> seconds. False if the text isn't
    // a time; `seconds` is then untouched. (Showing seconds as "mm:ss" is the
    // view's job: ViewText::formatOffset.)
    static bool parseTime(const std::string& text, long long& seconds);

private:
    std::string viewerUrl;
    long long offsetSeconds = 0;
};
