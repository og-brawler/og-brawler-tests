// SPDX-License-Identifier: BUSL-1.1
// docs/GoldenUnionCheckTest-rationale.md
#if WITH_LOW_LEVEL_TESTS

#include "catch_amalgamated.hpp"

#include "GoldenTraceFormat.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace
{

struct StoredTrace
{
    bool stored = false;
    goldenTrace::GoldenView golden;
    goldenTrace::EnvelopeView envelope;
};

constexpr std::string unsplitBodyName(std::string_view storedName)
{
    const std::size_t first = storedName.find('.');
    const std::size_t second = first == std::string_view::npos ? std::string_view::npos : storedName.find('.', first + 1u);
    if (second == std::string_view::npos)
        return std::string(storedName);
    const std::string_view segment = storedName.substr(first + 1u, second - first - 1u);
    const bool indexedBody = segment.size() > 4u && segment.starts_with("body")
        && std::all_of(segment.begin() + 4, segment.end(), [](char c) { return c >= '0' && c <= '9'; });
    if (!indexedBody)
        return std::string(storedName);
    return std::string(storedName.substr(0u, first + 1u)) + "body" + std::string(storedName.substr(second));
}

static_assert(unsplitBodyName("A.body3.WeaponAxis.position") == "A.body.WeaponAxis.position"
        && unsplitBodyName("G.body12.Projectile2.angularVelocity") == "G.body.Projectile2.angularVelocity"
        && unsplitBodyName("A.hit.body7") == "A.hit.body7" && unsplitBodyName("A.body7") == "A.body7"
        && unsplitBodyName("A.movement.body7.x") == "A.movement.body7.x" && unsplitBodyName("A.bodyx.y") == "A.bodyx.y"
        && unsplitBodyName("A.body.GuardAxis.rotation") == "A.body.GuardAxis.rotation",
    "unsplitBodyName maps exactly the second name segment body<digits> followed by a dot, to body");

} // namespace

#if __has_include("BrawlerJoltGolden.inl") && __has_include("BrawlerJoltGoldenEnvelope.inl")
namespace unionFlatUnsplit
{
#include "BrawlerJoltGolden.inl"
#include "BrawlerJoltGoldenEnvelope.inl"
} // namespace unionFlatUnsplit
namespace
{
StoredTrace flatUnsplit()
{
    using namespace unionFlatUnsplit;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace flatUnsplit() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Interaction/BrawlerJoltGoldenCore.inl") && __has_include("../Attacks/Interaction/BrawlerJoltGoldenCoreEnvelope.inl")
namespace unionFlatCore
{
#include "../Attacks/Interaction/BrawlerJoltGoldenCore.inl"
#include "../Attacks/Interaction/BrawlerJoltGoldenCoreEnvelope.inl"
} // namespace unionFlatCore
namespace
{
StoredTrace flatCore()
{
    using namespace unionFlatCore;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace flatCore() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Interaction/BrawlerJoltGoldenRadial.inl") && __has_include("../Attacks/Interaction/BrawlerJoltGoldenRadialEnvelope.inl")
namespace unionFlatRadial
{
#include "../Attacks/Interaction/BrawlerJoltGoldenRadial.inl"
#include "../Attacks/Interaction/BrawlerJoltGoldenRadialEnvelope.inl"
} // namespace unionFlatRadial
namespace
{
StoredTrace flatRadial()
{
    using namespace unionFlatRadial;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace flatRadial() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Interaction/BrawlerJoltGoldenProjectile.inl") && __has_include("../Attacks/Interaction/BrawlerJoltGoldenProjectileEnvelope.inl")
namespace unionFlatProjectile
{
#include "../Attacks/Interaction/BrawlerJoltGoldenProjectile.inl"
#include "../Attacks/Interaction/BrawlerJoltGoldenProjectileEnvelope.inl"
} // namespace unionFlatProjectile
namespace
{
StoredTrace flatProjectile()
{
    using namespace unionFlatProjectile;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace flatProjectile() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("BrawlerJoltSlopeGolden.inl") && __has_include("BrawlerJoltSlopeGoldenEnvelope.inl")
namespace unionSlopeUnsplit
{
#include "BrawlerJoltSlopeGolden.inl"
#include "BrawlerJoltSlopeGoldenEnvelope.inl"
} // namespace unionSlopeUnsplit
namespace
{
StoredTrace slopeUnsplit()
{
    using namespace unionSlopeUnsplit;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace slopeUnsplit() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Interaction/BrawlerJoltSlopeGoldenCore.inl") && __has_include("../Attacks/Interaction/BrawlerJoltSlopeGoldenCoreEnvelope.inl")
namespace unionSlopeCore
{
#include "../Attacks/Interaction/BrawlerJoltSlopeGoldenCore.inl"
#include "../Attacks/Interaction/BrawlerJoltSlopeGoldenCoreEnvelope.inl"
} // namespace unionSlopeCore
namespace
{
StoredTrace slopeCore()
{
    using namespace unionSlopeCore;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace slopeCore() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Interaction/BrawlerJoltSlopeGoldenRadial.inl") && __has_include("../Attacks/Interaction/BrawlerJoltSlopeGoldenRadialEnvelope.inl")
namespace unionSlopeRadial
{
#include "../Attacks/Interaction/BrawlerJoltSlopeGoldenRadial.inl"
#include "../Attacks/Interaction/BrawlerJoltSlopeGoldenRadialEnvelope.inl"
} // namespace unionSlopeRadial
namespace
{
StoredTrace slopeRadial()
{
    using namespace unionSlopeRadial;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace slopeRadial() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Interaction/BrawlerJoltSlopeGoldenProjectile.inl") && __has_include("../Attacks/Interaction/BrawlerJoltSlopeGoldenProjectileEnvelope.inl")
namespace unionSlopeProjectile
{
#include "../Attacks/Interaction/BrawlerJoltSlopeGoldenProjectile.inl"
#include "../Attacks/Interaction/BrawlerJoltSlopeGoldenProjectileEnvelope.inl"
} // namespace unionSlopeProjectile
namespace
{
StoredTrace slopeProjectile()
{
    using namespace unionSlopeProjectile;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace slopeProjectile() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("BrawlerJoltCoreGolden.inl") && __has_include("BrawlerJoltCoreGoldenEnvelope.inl")
namespace unionCoreUnsplit
{
#include "BrawlerJoltCoreGolden.inl"
#include "BrawlerJoltCoreGoldenEnvelope.inl"
} // namespace unionCoreUnsplit
namespace
{
StoredTrace coreUnsplit()
{
    using namespace unionCoreUnsplit;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace coreUnsplit() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("BrawlerJoltCoreGoldenCore.inl") && __has_include("BrawlerJoltCoreGoldenCoreEnvelope.inl")
namespace unionCoreCore
{
#include "BrawlerJoltCoreGoldenCore.inl"
#include "BrawlerJoltCoreGoldenCoreEnvelope.inl"
} // namespace unionCoreCore
namespace
{
StoredTrace coreCore()
{
    using namespace unionCoreCore;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace coreCore() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Radial/BrawlerJoltCoreGoldenRadial.inl") && __has_include("../Attacks/Radial/BrawlerJoltCoreGoldenRadialEnvelope.inl")
namespace unionCoreRadial
{
#include "../Attacks/Radial/BrawlerJoltCoreGoldenRadial.inl"
#include "../Attacks/Radial/BrawlerJoltCoreGoldenRadialEnvelope.inl"
} // namespace unionCoreRadial
namespace
{
StoredTrace coreRadial()
{
    using namespace unionCoreRadial;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace coreRadial() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("BrawlerJoltRadialGolden.inl") && __has_include("BrawlerJoltRadialGoldenEnvelope.inl")
namespace unionRadialUnsplit
{
#include "BrawlerJoltRadialGolden.inl"
#include "BrawlerJoltRadialGoldenEnvelope.inl"
} // namespace unionRadialUnsplit
namespace
{
StoredTrace radialUnsplit()
{
    using namespace unionRadialUnsplit;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace radialUnsplit() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Radial/BrawlerJoltRadialGoldenCore.inl") && __has_include("../Attacks/Radial/BrawlerJoltRadialGoldenCoreEnvelope.inl")
namespace unionRadialCore
{
#include "../Attacks/Radial/BrawlerJoltRadialGoldenCore.inl"
#include "../Attacks/Radial/BrawlerJoltRadialGoldenCoreEnvelope.inl"
} // namespace unionRadialCore
namespace
{
StoredTrace radialCore()
{
    using namespace unionRadialCore;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace radialCore() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Radial/BrawlerJoltRadialGoldenRadial.inl") && __has_include("../Attacks/Radial/BrawlerJoltRadialGoldenRadialEnvelope.inl")
namespace unionRadialRadial
{
#include "../Attacks/Radial/BrawlerJoltRadialGoldenRadial.inl"
#include "../Attacks/Radial/BrawlerJoltRadialGoldenRadialEnvelope.inl"
} // namespace unionRadialRadial
namespace
{
StoredTrace radialRadial()
{
    using namespace unionRadialRadial;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace radialRadial() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("BrawlerJoltProjectileGolden.inl") && __has_include("BrawlerJoltProjectileGoldenEnvelope.inl")
namespace unionProjectileUnsplit
{
#include "BrawlerJoltProjectileGolden.inl"
#include "BrawlerJoltProjectileGoldenEnvelope.inl"
} // namespace unionProjectileUnsplit
namespace
{
StoredTrace projectileUnsplit()
{
    using namespace unionProjectileUnsplit;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace projectileUnsplit() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Projectile/BrawlerJoltProjectileGoldenCore.inl") && __has_include("../Attacks/Projectile/BrawlerJoltProjectileGoldenCoreEnvelope.inl")
namespace unionProjectileCore
{
#include "../Attacks/Projectile/BrawlerJoltProjectileGoldenCore.inl"
#include "../Attacks/Projectile/BrawlerJoltProjectileGoldenCoreEnvelope.inl"
} // namespace unionProjectileCore
namespace
{
StoredTrace projectileCore()
{
    using namespace unionProjectileCore;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace projectileCore() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Projectile/BrawlerJoltProjectileGoldenProjectile.inl") && __has_include("../Attacks/Projectile/BrawlerJoltProjectileGoldenProjectileEnvelope.inl")
namespace unionProjectileProjectile
{
#include "../Attacks/Projectile/BrawlerJoltProjectileGoldenProjectile.inl"
#include "../Attacks/Projectile/BrawlerJoltProjectileGoldenProjectileEnvelope.inl"
} // namespace unionProjectileProjectile
namespace
{
StoredTrace projectileProjectile()
{
    using namespace unionProjectileProjectile;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace projectileProjectile() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Interaction/BrawlerJoltProjectileGoldenRadial.inl") && __has_include("../Attacks/Interaction/BrawlerJoltProjectileGoldenRadialEnvelope.inl")
namespace unionProjectileRadial
{
#include "../Attacks/Interaction/BrawlerJoltProjectileGoldenRadial.inl"
#include "../Attacks/Interaction/BrawlerJoltProjectileGoldenRadialEnvelope.inl"
} // namespace unionProjectileRadial
namespace
{
StoredTrace projectileRadial()
{
    using namespace unionProjectileRadial;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace projectileRadial() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("BrawlerJoltInteractionGolden.inl") && __has_include("BrawlerJoltInteractionGoldenEnvelope.inl")
namespace unionInteractionUnsplit
{
#include "BrawlerJoltInteractionGolden.inl"
#include "BrawlerJoltInteractionGoldenEnvelope.inl"
} // namespace unionInteractionUnsplit
namespace
{
StoredTrace interactionUnsplit()
{
    using namespace unionInteractionUnsplit;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace interactionUnsplit() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Interaction/BrawlerJoltInteractionGoldenCore.inl") && __has_include("../Attacks/Interaction/BrawlerJoltInteractionGoldenCoreEnvelope.inl")
namespace unionInteractionCore
{
#include "../Attacks/Interaction/BrawlerJoltInteractionGoldenCore.inl"
#include "../Attacks/Interaction/BrawlerJoltInteractionGoldenCoreEnvelope.inl"
} // namespace unionInteractionCore
namespace
{
StoredTrace interactionCore()
{
    using namespace unionInteractionCore;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace interactionCore() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Interaction/BrawlerJoltInteractionGoldenRadial.inl") && __has_include("../Attacks/Interaction/BrawlerJoltInteractionGoldenRadialEnvelope.inl")
namespace unionInteractionRadial
{
#include "../Attacks/Interaction/BrawlerJoltInteractionGoldenRadial.inl"
#include "../Attacks/Interaction/BrawlerJoltInteractionGoldenRadialEnvelope.inl"
} // namespace unionInteractionRadial
namespace
{
StoredTrace interactionRadial()
{
    using namespace unionInteractionRadial;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace interactionRadial() { return StoredTrace{}; }
} // namespace
#endif

#if __has_include("../Attacks/Interaction/BrawlerJoltInteractionGoldenProjectile.inl") && __has_include("../Attacks/Interaction/BrawlerJoltInteractionGoldenProjectileEnvelope.inl")
namespace unionInteractionProjectile
{
#include "../Attacks/Interaction/BrawlerJoltInteractionGoldenProjectile.inl"
#include "../Attacks/Interaction/BrawlerJoltInteractionGoldenProjectileEnvelope.inl"
} // namespace unionInteractionProjectile
namespace
{
StoredTrace interactionProjectile()
{
    using namespace unionInteractionProjectile;
    return StoredTrace{ true, goldenTrace::goldenViewOf(goldenTraceData::kGoldenHeader, goldenTraceData::kGoldenFields,
                                  goldenTraceData::kGoldenTicks, goldenTraceData::kGoldenValues),
        goldenTrace::envelopeViewOf(goldenTraceEnvelopeData::kEnvelopeHeader, goldenTraceEnvelopeData::kEnvelopeNudges,
            goldenTraceEnvelopeData::kEnvelopeTicks, goldenTraceEnvelopeData::kEnvelopeValues) };
}
} // namespace
#else
namespace
{
StoredTrace interactionProjectile() { return StoredTrace{}; }
} // namespace
#endif

namespace
{

std::string joined(const std::vector<std::string>& names)
{
    std::string text;
    for (const std::string& name : names)
        text += (text.empty() ? "" : ", ") + name;
    return text;
}

std::string characterPrefixOf(std::string_view name)
{
    return std::string(name.substr(0u, name.find('.') + 1u));
}

struct OwnerTrace
{
    const char* owner;
    StoredTrace stored;
};

struct UnionReport
{
    std::vector<std::string> missing;
    std::vector<std::string> unmappedOwnerFields;
    std::vector<std::string> repeated;
    std::vector<std::string> shapeMismatches;
    std::vector<std::string> headerProblems;
    std::vector<std::string> unexpectedUnmapped;
    std::vector<std::string> unstoredNotUnmapped;
    std::vector<std::string> unstoredNotConstant;
    std::size_t unsplitFields = 0;
    std::size_t ownerFields = 0;
    std::size_t unstoredFields = 0;
    std::size_t constantUnstoredFields = 0;
    std::size_t samples = 0;
    std::size_t valuesCompared = 0;
    std::size_t unsplitValuesCovered = 0;
    std::size_t differingValues = 0;
    std::size_t negativeZeroOnlyValues = 0;
    std::string firstDifference;
    std::size_t envelopeValuesCompared = 0;
    std::size_t envelopeDiffering = 0;
    std::size_t envelopeFromUnstoredOwner = 0;
    std::string firstEnvelopeDifference;
};

uint32_t valuesPerSample(const goldenTrace::GoldenView& golden)
{
    uint32_t count = 0;
    for (std::size_t field = 0; field < golden.fieldCount; ++field)
        count += golden.fields[field].components;
    return count;
}

void compareHeaders(const char* owner, const StoredTrace& unsplit, const StoredTrace& ownerTrace, UnionReport& report)
{
    const goldenTrace::GoldenHeader& a = *unsplit.golden.header;
    const goldenTrace::GoldenHeader& b = *ownerTrace.golden.header;
    const std::string who = owner;
    if (a.formatVersion != b.formatVersion || a.axisFrame != b.axisFrame
        || std::bit_cast<uint32_t>(a.unitsPerMetre) != std::bit_cast<uint32_t>(b.unitsPerMetre)
        || std::bit_cast<uint32_t>(a.dtSeconds) != std::bit_cast<uint32_t>(b.dtSeconds) || a.scenarioTicks != b.scenarioTicks
        || std::string_view(a.generator) != std::string_view(b.generator))
        report.headerProblems.push_back(who + " golden header");
    if (unsplit.golden.tickCount != ownerTrace.golden.tickCount
        || !std::equal(unsplit.golden.ticks, unsplit.golden.ticks + unsplit.golden.tickCount, ownerTrace.golden.ticks))
        report.headerProblems.push_back(who + " golden ticks");
    const goldenTrace::EnvelopeHeader& e = *unsplit.envelope.header;
    const goldenTrace::EnvelopeHeader& f = *ownerTrace.envelope.header;
    if (e.formatVersion != f.formatVersion || e.runs != f.runs || e.axisFrame != f.axisFrame
        || std::bit_cast<uint32_t>(e.unitsPerMetre) != std::bit_cast<uint32_t>(f.unitsPerMetre))
        report.headerProblems.push_back(who + " envelope header");
    bool nudgesEqual = unsplit.envelope.nudgeCount == ownerTrace.envelope.nudgeCount;
    for (std::size_t index = 0; nudgesEqual && index < unsplit.envelope.nudgeCount; ++index)
    {
        const goldenTrace::NudgeRecord& x = unsplit.envelope.nudges[index];
        const goldenTrace::NudgeRecord& y = ownerTrace.envelope.nudges[index];
        nudgesEqual = x.characterId == y.characterId && x.component == y.component && x.direction == y.direction;
    }
    if (!nudgesEqual)
        report.headerProblems.push_back(who + " envelope nudges");
    if (unsplit.envelope.tickCount != ownerTrace.envelope.tickCount
        || !std::equal(unsplit.envelope.ticks, unsplit.envelope.ticks + unsplit.envelope.tickCount, ownerTrace.envelope.ticks)
        || ownerTrace.envelope.valueCount != ownerTrace.envelope.tickCount * goldenTrace::kTagCount)
        report.headerProblems.push_back(who + " envelope ticks");
}

UnionReport compareStored(const StoredTrace& unsplit, const std::vector<OwnerTrace>& owners,
    const std::vector<std::string>& unstoredOwnerSuffixes)
{
    UnionReport report;
    const goldenTrace::GoldenView& golden = unsplit.golden;
    report.unsplitFields = golden.fieldCount;
    report.samples = golden.tickCount;
    const uint32_t unsplitPerSample = valuesPerSample(golden);

    struct Slot
    {
        std::size_t field;
        uint32_t offset;
    };
    std::unordered_map<std::string, Slot> unsplitByName;
    std::vector<std::string> characterPrefixes;
    uint32_t offset = 0;
    for (std::size_t field = 0; field < golden.fieldCount; ++field)
    {
        const std::string mapped = unsplitBodyName(golden.fields[field].name);
        if (!unsplitByName.emplace(mapped, Slot{ field, offset }).second)
            report.repeated.push_back(std::string("unsplit ") + golden.fields[field].name);
        const std::string prefix = characterPrefixOf(golden.fields[field].name);
        if (std::find(characterPrefixes.begin(), characterPrefixes.end(), prefix) == characterPrefixes.end())
            characterPrefixes.push_back(prefix);
        offset += golden.fields[field].components;
    }
    std::vector<std::size_t> mappedCount(golden.fieldCount, 0u);

    for (const OwnerTrace& owner : owners)
    {
        if (!owner.stored.stored)
        {
            report.missing.push_back(owner.owner);
            continue;
        }
        compareHeaders(owner.owner, unsplit, owner.stored, report);
        const goldenTrace::GoldenView& part = owner.stored.golden;
        const uint32_t partPerSample = valuesPerSample(part);
        report.ownerFields += part.fieldCount;
        uint32_t partOffset = 0;
        for (std::size_t field = 0; field < part.fieldCount; ++field)
        {
            const goldenTrace::FieldRecord& record = part.fields[field];
            const auto found = unsplitByName.find(record.name);
            const uint32_t thisOffset = partOffset;
            partOffset += record.components;
            if (found == unsplitByName.end())
            {
                report.unmappedOwnerFields.push_back(std::string(owner.owner) + " " + record.name);
                continue;
            }
            const goldenTrace::FieldRecord& target = golden.fields[found->second.field];
            if (++mappedCount[found->second.field] > 1u)
                report.repeated.push_back(std::string(owner.owner) + " " + record.name);
            if (target.tag != record.tag || target.components != record.components)
            {
                report.shapeMismatches.push_back(std::string(target.name) + " -> " + owner.owner + " " + record.name);
                continue;
            }
            if (part.tickCount != golden.tickCount || part.valueCount != std::size_t(partPerSample) * part.tickCount)
                continue;
            for (std::size_t sample = 0; sample < golden.tickCount; ++sample)
            {
                for (uint32_t component = 0; component < record.components; ++component)
                {
                    const double expected = golden.values[sample * unsplitPerSample + found->second.offset + component];
                    const double actual = part.values[sample * partPerSample + thisOffset + component];
                    ++report.valuesCompared;
                    if (std::bit_cast<uint64_t>(expected) == std::bit_cast<uint64_t>(actual))
                        continue;
                    ++report.differingValues;
                    const bool negativeZeroOnly = goldenTrace::sameBitsOrBothZero(expected, actual);
                    report.negativeZeroOnlyValues += negativeZeroOnly ? 1u : 0u;
                    if (report.firstDifference.empty())
                        report.firstDifference = "tick " + std::to_string(golden.ticks[sample]) + " field '" + target.name + "' ("
                            + owner.owner + " '" + record.name + "') component " + std::to_string(component) + ": unsplit "
                            + goldenTrace::formatDouble(expected) + " " + owner.owner + " " + goldenTrace::formatDouble(actual)
                            + (negativeZeroOnly ? " (a negative-zero difference)" : "");
                }
            }
        }
    }

    std::vector<std::string> unstoredNames;
    for (const std::string& prefix : characterPrefixes)
        for (const std::string& suffix : unstoredOwnerSuffixes)
            unstoredNames.push_back(prefix + suffix);
    report.unstoredFields = unstoredNames.size();
    for (const std::string& name : unstoredNames)
    {
        const auto found = unsplitByName.find(name);
        if (found == unsplitByName.end() || mappedCount[found->second.field] != 0u)
            report.unstoredNotUnmapped.push_back(name);
    }
    for (std::size_t field = 0; field < golden.fieldCount; ++field)
    {
        if (mappedCount[field] != 0u)
        {
            report.unsplitValuesCovered += std::size_t(golden.fields[field].components) * golden.tickCount;
            continue;
        }
        const std::string mapped = unsplitBodyName(golden.fields[field].name);
        if (std::find(unstoredNames.begin(), unstoredNames.end(), mapped) == unstoredNames.end())
        {
            report.unexpectedUnmapped.push_back(golden.fields[field].name);
            continue;
        }
        const Slot slot = unsplitByName.at(mapped);
        bool constant = true;
        for (std::size_t sample = 1; constant && sample < golden.tickCount; ++sample)
            for (uint32_t component = 0; component < golden.fields[field].components; ++component)
                constant = constant
                    && std::bit_cast<uint64_t>(golden.values[sample * unsplitPerSample + slot.offset + component])
                        == std::bit_cast<uint64_t>(golden.values[slot.offset + component]);
        if (constant)
        {
            ++report.constantUnstoredFields;
            report.unsplitValuesCovered += std::size_t(golden.fields[field].components) * golden.tickCount;
        }
        else
            report.unstoredNotConstant.push_back(golden.fields[field].name);
    }

    const goldenTrace::EnvelopeView& envelope = unsplit.envelope;
    if (envelope.valueCount != envelope.tickCount * goldenTrace::kTagCount)
    {
        report.headerProblems.push_back("unsplit envelope shape");
        return report;
    }
    for (std::size_t row = 0; row < envelope.tickCount; ++row)
    {
        for (std::size_t tag = 0; tag < goldenTrace::kTagCount; ++tag)
        {
            double largest = 0.0;
            std::string largestOwner = "none";
            for (const OwnerTrace& owner : owners)
            {
                if (!owner.stored.stored || owner.stored.envelope.tickCount != envelope.tickCount
                    || owner.stored.envelope.valueCount != envelope.valueCount)
                    continue;
                const double value = owner.stored.envelope.values[row * goldenTrace::kTagCount + tag];
                if (value > largest)
                {
                    largest = value;
                    largestOwner = owner.owner;
                }
            }
            const double expected = envelope.values[row * goldenTrace::kTagCount + tag];
            ++report.envelopeValuesCompared;
            if (std::bit_cast<uint64_t>(expected) == std::bit_cast<uint64_t>(largest))
                continue;
            ++report.envelopeDiffering;
            const bool fromUnstored = expected > largest;
            report.envelopeFromUnstoredOwner += fromUnstored ? 1u : 0u;
            if (report.firstEnvelopeDifference.empty())
                report.firstEnvelopeDifference = "tick " + std::to_string(envelope.ticks[row]) + " tag '"
                    + std::string(1, goldenTrace::kTagLetters[tag]) + "': unsplit " + goldenTrace::formatDouble(expected)
                    + ", the stored owners' largest " + goldenTrace::formatDouble(largest) + " (" + largestOwner + ")"
                    + (fromUnstored ? ", so the unsplit value comes from an owner the scene does not store" : "");
        }
    }
    return report;
}

std::vector<std::string> ownerSuffixesOf(const StoredTrace& source)
{
    std::vector<std::string> suffixes;
    if (!source.stored)
        return suffixes;
    const std::string first = characterPrefixOf(source.golden.fields[0].name);
    for (std::size_t field = 0; field < source.golden.fieldCount; ++field)
    {
        const std::string_view name = source.golden.fields[field].name;
        if (name.starts_with(first))
            suffixes.emplace_back(name.substr(first.size()));
    }
    return suffixes;
}

void requireTheOwnersTogetherAreTheUnsplitTrace(const char* scene, const StoredTrace& unsplit, const std::vector<OwnerTrace>& owners,
    const char* unstoredOwner, const StoredTrace& unstoredOwnerListSource)
{
    INFO("scene " << scene);
    CHECK(unsplit.stored);
    if (!unsplit.stored)
        return;
    const std::vector<std::string> suffixes = unstoredOwner[0] == '\0' ? std::vector<std::string>{} : ownerSuffixesOf(unstoredOwnerListSource);
    const UnionReport report = compareStored(unsplit, owners, suffixes);
    std::string ownerNames;
    for (const OwnerTrace& owner : owners)
        ownerNames += (ownerNames.empty() ? "" : ",") + std::string(owner.owner);
    std::printf("[GoldenUnion] scene=%s owners=%s unstored=%s unsplitFields=%zu ownerFields=%zu unstoredFields=%zu "
                "constantUnstoredFields=%zu samples=%zu valuesCompared=%zu differingValues=%zu negativeZeroOnly=%zu "
                "envelopeValuesCompared=%zu envelopeDiffering=%zu envelopeFromUnstoredOwner=%zu\n",
        scene, ownerNames.c_str(), unstoredOwner[0] == '\0' ? "none" : unstoredOwner, report.unsplitFields, report.ownerFields,
        report.unstoredFields, report.constantUnstoredFields, report.samples, report.valuesCompared, report.differingValues,
        report.negativeZeroOnlyValues, report.envelopeValuesCompared, report.envelopeDiffering, report.envelopeFromUnstoredOwner);
    if (!report.firstDifference.empty())
        std::printf("[GoldenUnion.firstDifference] scene=%s %s\n", scene, report.firstDifference.c_str());
    if (!report.firstEnvelopeDifference.empty())
        std::printf("[GoldenUnion.firstEnvelopeDifference] scene=%s %s\n", scene, report.firstEnvelopeDifference.c_str());

    CHECK(report.firstDifference == "");
    CHECK(report.differingValues == 0u);
    CHECK(report.firstEnvelopeDifference == "");
    CHECK(report.envelopeDiffering == 0u);
    CHECK(joined(report.missing) == "");
    CHECK(joined(report.headerProblems) == "");
    CHECK(joined(report.unmappedOwnerFields) == "");
    CHECK(joined(report.repeated) == "");
    CHECK(joined(report.shapeMismatches) == "");
    CHECK(joined(report.unexpectedUnmapped) == "");
    CHECK(joined(report.unstoredNotUnmapped) == "");
    CHECK(joined(report.unstoredNotConstant) == "");
    CHECK(report.unstoredFields == report.constantUnstoredFields);
    CHECK(report.unsplitValuesCovered == unsplit.golden.valueCount);
    CHECK(report.envelopeValuesCompared == unsplit.envelope.valueCount);
}

} // namespace

TEST_CASE("GoldenUnionCheck.Flat", "[GoldenTrace]")
{
    requireTheOwnersTogetherAreTheUnsplitTrace("flat", flatUnsplit(), { OwnerTrace{ "core", flatCore() }, OwnerTrace{ "radial", flatRadial() }, OwnerTrace{ "projectile", flatProjectile() } }, "", StoredTrace{});
}

TEST_CASE("GoldenUnionCheck.Slope", "[GoldenTrace]")
{
    requireTheOwnersTogetherAreTheUnsplitTrace("slope", slopeUnsplit(), { OwnerTrace{ "core", slopeCore() }, OwnerTrace{ "radial", slopeRadial() }, OwnerTrace{ "projectile", slopeProjectile() } }, "", StoredTrace{});
}

TEST_CASE("GoldenUnionCheck.Core", "[GoldenTrace]")
{
    requireTheOwnersTogetherAreTheUnsplitTrace("core", coreUnsplit(), { OwnerTrace{ "core", coreCore() }, OwnerTrace{ "radial", coreRadial() } }, "projectile", interactionProjectile());
}

TEST_CASE("GoldenUnionCheck.Radial", "[GoldenTrace]")
{
    requireTheOwnersTogetherAreTheUnsplitTrace("radial", radialUnsplit(), { OwnerTrace{ "core", radialCore() }, OwnerTrace{ "radial", radialRadial() } }, "projectile", interactionProjectile());
}

TEST_CASE("GoldenUnionCheck.Projectile", "[GoldenTrace]")
{
    requireTheOwnersTogetherAreTheUnsplitTrace("projectile", projectileUnsplit(), { OwnerTrace{ "core", projectileCore() }, OwnerTrace{ "projectile", projectileProjectile() }, OwnerTrace{ "radial", projectileRadial() } }, "", StoredTrace{});
}

TEST_CASE("GoldenUnionCheck.Interaction", "[GoldenTrace]")
{
    requireTheOwnersTogetherAreTheUnsplitTrace("interaction", interactionUnsplit(), { OwnerTrace{ "core", interactionCore() }, OwnerTrace{ "radial", interactionRadial() }, OwnerTrace{ "projectile", interactionProjectile() } }, "", StoredTrace{});
}

#endif
