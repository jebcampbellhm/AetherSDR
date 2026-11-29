#include "RadioBackendFactory.h"

#include "anan/AnanBackend.h"
#include "flex/FlexBackend.h"
#include "hl2/Hl2Backend.h"
#include "icom/IcomCivBackend.h"
#include "sim/SimBackend.h"
#include "web888/Web888Backend.h"
#include "nrsp/NrspBackend.h"
#ifdef HAVE_WEBSOCKETS
#include "aetherd/RemoteEngineBackend.h"
#endif
#ifdef AETHER_BACKEND_RTL
#include "rtl/RtlSdrBackend.h"
#endif

#include <QCoreApplication>

namespace AetherSDR {
std::unique_ptr<IRadioBackend> createRadioBackend(const QString& family, QString* unavailableReason)
{
    const QString name = family.toLower();
    if (name == QStringLiteral("nrsp")) { return std::make_unique<NrspBackend>(); }
    if (name == QStringLiteral("hl2")) {
        return std::make_unique<hl2::Hl2Backend>();
    }
    if (name == QStringLiteral("anan")) {
        return std::make_unique<anan::AnanBackend>();
    }
    if (name == QStringLiteral("icom")) {
        return std::make_unique<icom::IcomCivBackend>();
    }
    if (name == QStringLiteral("sim")) {
        return std::make_unique<SimBackend>();
    }
    if (name == QStringLiteral("aetherd")) {
#ifdef HAVE_WEBSOCKETS
        return std::make_unique<aetherd::RemoteEngineBackend>();
#else
        *unavailableReason = QCoreApplication::translate("AetherSDR::RadioModel",
            "This build has no Qt WebSockets, so it cannot reach a remote engine.");
        return nullptr;
#endif
    }
    if (name == QStringLiteral("rtl")) {
#ifdef AETHER_BACKEND_RTL
        return std::make_unique<rtl::RtlSdrBackend>();
#else
        *unavailableReason = QCoreApplication::translate("AetherSDR::RadioModel",
            "This build has no RTL-SDR support — librtlsdr or fftw3f was unavailable when AetherSDR was compiled.");
        return nullptr;
#endif
    }
    if (name == QStringLiteral("web888")) {
#ifdef HAVE_WEBSOCKETS
        return std::make_unique<Web888Backend>();
#else
        *unavailableReason = QCoreApplication::translate("AetherSDR::RadioModel",
            "This build does not include support for the selected radio type.");
        return nullptr;
#endif
    }
    Q_UNUSED(unavailableReason);
    return std::make_unique<FlexBackend>();
}
}
