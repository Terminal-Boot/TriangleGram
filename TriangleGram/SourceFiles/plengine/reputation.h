#pragma once

#include "plengine/reputation_plugin_api.h"
#include <QtCore/QString>
#include <rpl/producer.h>

namespace PLEngine {

bool RegisterReputationPlugin(const TriangleGramReputationPluginV1 *plugin);
void RevokeReputationPlugins();
rpl::producer<> ReputationChanges();
QString ReputationWarning(uint64_t peerId, uint32_t peerKind, bool russian);

}
