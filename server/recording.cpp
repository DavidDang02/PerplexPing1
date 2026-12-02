#include "recording.h"

#include <algorithm>
#include <cctype>
#include <utility>
#include <chrono>
#include <cstdlib>
#include <string>
#include <vector>

Recording::Recording() : viewerUrl(""), offsetSeconds(0) {}

Recording::Recording(std::string viewerUrl, long long offsetSeconds)
    : viewerUrl(std::move(viewerUrl)), offsetSeconds(offsetSeconds) {}

const std::string& Recording::getViewerUrl() const {
    return this->viewerUrl;
}

long long Recording::getOffsetSeconds() const {
    return this->offsetSeconds;
}

std::string Recording::toEmbedLink(const std::string& viewerLink) {
    static const std::string kViewerPage = "/pages/viewer.aspx";
    static const std::vector<std::pair<std::string, std::string>> kEmbedOptions = {
        {"autoplay", "true"},  {"offerviewer", "false"},   {"showtitle", "false"},
        {"showbrand", "false"}, {"interactivity", "none"},
    };

    std::string link = viewerLink;
    std::string fragment;
    if (const size_t hash = link.find('#'); hash != std::string::npos) {
        fragment = link.substr(hash);
        link.erase(hash);
    }
    const size_t question = link.find('?');
    std::string base = link.substr(0, question);
    const std::string query = question == std::string::npos ? "" : link.substr(question + 1);

    // Find "/Pages/Viewer.aspx" at the end of the path, ignoring case.
    std::string lowerBase = base;
    std::transform(lowerBase.begin(), lowerBase.end(), lowerBase.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (lowerBase.size() < kViewerPage.size() ||
        lowerBase.compare(lowerBase.size() - kViewerPage.size(), kViewerPage.size(), kViewerPage) != 0) {
        return viewerLink;
    }
    base.replace(base.size() - std::string("viewer.aspx").size(), std::string("viewer.aspx").size(),
                 "Embed.aspx");

    // Keep every parameter except the embed options, which go on the end.
    std::string kept;
    size_t pos = 0;
    while (pos < query.size()) {
        size_t amp = query.find('&', pos);
        if (amp == std::string::npos) {
            amp = query.size();
        }
        const std::string param = query.substr(pos, amp - pos);
        const std::string key = param.substr(0, param.find('='));
        const bool isOption = std::any_of(kEmbedOptions.begin(), kEmbedOptions.end(),
                                          [&key](const auto& option) { return option.first == key; });
        if (!param.empty() && !isOption) {
            kept += (kept.empty() ? "" : "&") + param;
        }
        pos = amp + 1;
    }
    for (const auto& [key, value] : kEmbedOptions) {
        kept += (kept.empty() ? "" : "&") + key + "=" + value;
    }
    return base + "?" + kept + fragment;
}

long long Recording::getVideoSeconds(long long sessionSeconds) const {
    return sessionSeconds + this->offsetSeconds;
}

std::string Recording::getLinkAt(long long sessionSeconds) const {
    // Open a little before the moment, so the student hears what led up to
    // the confusion (R4), but never before the video starts.
    const long long videoSeconds =
        std::max(0LL, this->getVideoSeconds(sessionSeconds) - kLeadInSeconds);

    // Split off any #fragment, then rebuild the query without an existing
    // "start" parameter (matched by its exact key, so "restart=1" stays).
    std::string link = this->viewerUrl;
    std::string fragment;
    if (const size_t hash = link.find('#'); hash != std::string::npos) {
        fragment = link.substr(hash);
        link.erase(hash);
    }
    std::string base = link;
    std::string kept;
    if (const size_t question = link.find('?'); question != std::string::npos) {
        base = link.substr(0, question);
        const std::string query = link.substr(question + 1);
        size_t pos = 0;
        while (pos <= query.size()) {
            size_t amp = query.find('&', pos);
            if (amp == std::string::npos) {
                amp = query.size();
            }
            const std::string param = query.substr(pos, amp - pos);
            const std::string key = param.substr(0, param.find('='));
            if (!param.empty() && key != "start") {
                kept += (kept.empty() ? "" : "&") + param;
            }
            pos = amp + 1;
        }
    }
    const std::string start = "start=" + std::to_string(videoSeconds);
    return base + "?" + (kept.empty() ? start : kept + "&" + start) + fragment;
}

bool Recording::parseTime(const std::string& text, long long& seconds) {
    // "[-]h:mm:ss", "[-]m:ss" or "[-]s". Minutes and seconds after a ':'
    // must be 0-59; each part at most 6 digits (no overflow before the
    // 24 h check). Anything else is not a time and `seconds` is untouched.
    size_t pos = 0;
    const bool negative = !text.empty() && text[0] == '-';
    if (negative) {
        pos = 1;
    }
    if (pos >= text.size() || text.back() == ':') {
        return false;  // "", "-", "1:"
    }
    std::vector<long long> parts;
    while (pos <= text.size()) {
        size_t next = text.find(':', pos);
        if (next == std::string::npos) {
            next = text.size();
        }
        const std::string part = text.substr(pos, next - pos);
        if (part.empty() || part.size() > 6) {
            return false;
        }
        for (char c : part) {
            if (c < '0' || c > '9') {
                return false;
            }
        }
        parts.push_back(std::stoll(part));
        pos = next + 1;
    }
    if (parts.size() > 3) {
        return false;
    }
    for (size_t i = 1; i < parts.size(); ++i) {
        if (parts[i] > 59) {
            return false;  // "1:75"
        }
    }
    long long total = 0;
    for (long long part : parts) {
        total = total * 60 + part;
    }
    if (negative) {
        total = -total;
    }
    if (std::llabs(total) > kMaxOffsetSeconds) {
        return false;
    }
    seconds = total;
    return true;
}
