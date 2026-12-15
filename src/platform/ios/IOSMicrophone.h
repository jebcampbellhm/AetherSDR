#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace AetherSDR {

enum class IOSMicUse { Primary, Monitor, Tone };

// A delayed iPadOS reply must not restart a cancelled test or belong to
// a different radio after a disconnect.
class IOSMicRequests {
public:
    using Ticket = std::uint64_t;
    Ticket change(IOSMicUse use) { return ++m_revision[static_cast<std::size_t>(use)]; }
    bool current(IOSMicUse use, Ticket ticket) const
    {
        return ticket == m_revision[static_cast<std::size_t>(use)];
    }

private:
    std::array<Ticket, 3> m_revision{};
};

// Audio-thread state. A local DSP test can borrow the input without
// granting the radio a microphone route. A failed open consumes the attempt
// until an explicit action or input change, never a capability refresh.
class IOSMicAccess {
public:
    bool set(IOSMicUse use, bool on)
    {
        bool& active = m_active[static_cast<std::size_t>(use)];
        if (active == on) { return false; }
        active = on;
        if (on) { rearm(); }
        return true;
    }
    bool testing() const { return active(IOSMicUse::Monitor) || active(IOSMicUse::Tone); }
    bool primary() const { return active(IOSMicUse::Primary); }
    bool wanted() const { return primary() || testing(); }
    bool beginOpen()
    {
        if (!wanted() || m_attempted) { return false; }
        m_attempted = true;
        return true;
    }
    void rearm() { m_attempted = false; }

private:
    bool active(IOSMicUse use) const { return m_active[static_cast<std::size_t>(use)]; }
    std::array<bool, 3> m_active{};
    bool m_attempted{false};
};

bool prepareIOSMicrophone();
void finishIOSMicrophone();

} // namespace AetherSDR
