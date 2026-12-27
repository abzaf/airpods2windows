#pragma once

#include "pods-report.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>

namespace airpods {
enum class VerificationStep { open, close, reopen, matched, timedOut, ambiguous };

template<class Sender>
class Verification {
public:
    explicit Verification(Clock::time_point now) : deadline(now + std::chrono::seconds(60)) {}

    void enableTrace(const std::filesystem::path& path) {
        trace.open(path, std::ios::app);
        if (trace) trace << "\nVerification started: open step (60 seconds).\n" << std::flush;
    }

    VerificationStep step = VerificationStep::open;

    Clock::time_point nextWake() const { return settle.value_or(deadline); }

    void observe(const Sender& sender, const PodsReport& report, Clock::time_point now) {
        if (step > VerificationStep::reopen) return;
        if (now >= deadline || (settle && now >= *settle)) {
            logPacket(sender, report, "rejected: step collection window ended");
            return;
        }
        if (report.model != 0x2027) {
            logPacket(sender, report, "rejected: model is not AirPods Pro 3");
            return;
        }

        const auto stage = static_cast<size_t>(step);
        const bool recordedClosed = step == VerificationStep::reopen && !report.lidOpen && report.bothInCase &&
            (closedCounters.size() < 64 || closedCounters.contains(sender));
        if (recordedClosed)
            closedCounters.insert_or_assign(sender, report.lidCounter);

        const auto closed = closedCounters.find(sender);
        const bool freshOpening = step == VerificationStep::reopen && report.bothInCase &&
            closed != closedCounters.end() && report.lidCounter == ((closed->second + 1) & 7);
        if (report.lidOpen != (step != VerificationStep::close)) {
            logPacket(sender, report, recordedClosed
                ? "saved closed report for reopen; still waiting for lid open"
                : "rejected: lid state does not match this step");
            return;
        }
        if (stage != 0 && !reports[stage - 1].contains(sender) && !freshOpening) {
            const char* reason = "rejected: candidate was absent from the previous step";
            if (step == VerificationStep::reopen) {
                if (!report.bothInCase)
                    reason = "rejected: new candidate did not report both earbuds in the case";
                else if (closed == closedCounters.end())
                    reason = "rejected: new candidate has no closed report during reopen";
                else
                    reason = "rejected: new candidate's counter did not advance from its closed report";
            }
            logPacket(sender, report, reason);
            return;
        }

        auto& current = reports[stage];
        if (current.size() >= 64 && !current.contains(sender)) {
            logPacket(sender, report, "rejected: exceeded candidate limit");
            step = VerificationStep::ambiguous;
            return;
        }
        const auto [entry, inserted] = current.try_emplace(sender,
            Evidence{report.lidCounter, report.fromLeft, report.bothInCase});
        auto& sample = entry->second;
        if (!inserted) {
            sample.consistent &= sample.counter == report.lidCounter && sample.left == report.fromLeft;
            sample.inCase |= report.bothInCase;
        }
        logPacket(sender, report, !sample.consistent ? "accepted report; evidence changed within this step"
            : freshOpening ? "accepted: own closed-to-open evidence" : "accepted for this step");
        if (!settle) settle = std::min(deadline, now + std::chrono::seconds(3));
    }

    std::set<Sender> advance(Clock::time_point now) {
        if (step > VerificationStep::reopen) return {};
        if (!settle || now < *settle) {
            if (now >= deadline) {
                if (trace) trace << stepName() << " timed out: no eligible reports.\n" << std::flush;
                step = VerificationStep::timedOut;
            }
            return {};
        }
        if (trace) trace << stepName() << " completed: " << reports[static_cast<size_t>(step)].size()
                         << " eligible candidate(s).\n" << std::flush;
        if (step == VerificationStep::reopen) {
            auto members = match();
            if (trace && !members.empty()) {
                for (const auto& sender : members)
                    trace << "Verified candidate " << (aliases.contains(sender) ? aliases.at(sender) : 0) << " for this session.\n";
                trace << std::flush;
            }
            step = members.empty() ? VerificationStep::ambiguous : VerificationStep::matched;
            return members;
        }
        step = step == VerificationStep::open ? VerificationStep::close : VerificationStep::reopen;
        deadline = now + std::chrono::seconds(60);
        settle.reset();
        if (trace) trace << "Waiting for " << stepName() << " (60 seconds).\n" << std::flush;
        return {};
    }

private:
    const char* stepName() const {
        switch (step) {
        case VerificationStep::open: return "open";
        case VerificationStep::close: return "close";
        case VerificationStep::reopen: return "reopen";
        default: return "complete";
        }
    }

    void logPacket(const Sender& sender, const PodsReport& report, const char* decision) {
        if (!trace) return;
        if (aliases.size() >= 256 && !aliases.contains(sender)) return;
        const auto alias = aliases.try_emplace(sender, aliases.size() + 1).first;
        if (packetLines++ >= 4096) {
            if (packetLines == 4097) trace << "Packet trace limit reached.\n" << std::flush;
            return;
        }
        trace << stepName() << " candidate " << alias->second
              << " model=0x" << std::hex << report.model << std::dec
              << " lid=" << (report.lidOpen ? "open" : "closed")
              << " counter=" << static_cast<unsigned>(report.lidCounter)
              << " both-in-case=" << report.bothInCase
              << " reports=" << (report.fromLeft ? "left" : "right")
              << " | " << decision << '\n' << std::flush;
    }

    std::set<Sender> rejectMatch(const char* reason) {
        if (trace) trace << "Match rejected: " << reason << '\n' << std::flush;
        return {};
    }

    struct Evidence {
        uint8_t counter;
        bool left;
        bool inCase;
        bool consistent = true;
    };

    std::set<Sender> match() {
        const auto& reopened = reports.back();
        if (reopened.size() == 1) return {reopened.begin()->first};
        if (reopened.size() != 2) return rejectMatch("expected one or two eligible candidates");
        const auto a = reopened.begin();
        const auto b = std::next(a);
        if (!reports[1].contains(a->first) || !reports[1].contains(b->first))
            return rejectMatch("two-candidate match requires both candidates in the close step");
        const auto counter = reports[1].at(a->first).counter;
        for (size_t stage = 0; stage < reports.size(); ++stage) {
            const auto& first = reports[stage].at(a->first);
            const auto& second = reports[stage].at(b->first);
            const auto expected = stage == 2 ? (counter + 1) & 7 : counter;
            if (!first.consistent || !second.consistent)
                return rejectMatch("candidate side or counter changed within a step");
            if (!first.inCase || !second.inCase)
                return rejectMatch("both earbuds in case was missing in a step");
            if (first.left != a->second.left || second.left != b->second.left || first.left == second.left)
                return rejectMatch("reporting sides did not identify one left and one right candidate");
            if (first.counter != expected || second.counter != expected)
                return rejectMatch("lid counters did not follow the open/close/reopen sequence");
        }
        return {a->first, b->first};
    }

    std::ofstream trace;
    std::map<Sender, size_t> aliases;
    size_t packetLines = 0;
    std::array<std::map<Sender, Evidence>, 3> reports;
    std::map<Sender, uint8_t> closedCounters;
    Clock::time_point deadline;
    std::optional<Clock::time_point> settle;
};
}
