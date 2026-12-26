#pragma once

#include "base/basic_types.h"

class QDateTime;

namespace base {
namespace unixtime {


[[nodiscard]] TimeId now();
void update(TimeId now, bool force = false);
[[nodiscard]] rpl::producer<> updates();

[[nodiscard]] QDateTime parse(TimeId value);
[[nodiscard]] TimeId serialize(const QDateTime &date);

[[nodiscard]] bool http_valid();
[[nodiscard]] TimeId http_now();
void http_update(TimeId now);
void http_invalidate();

[[nodiscard]] uint64 mtproto_msg_id();

}
}
