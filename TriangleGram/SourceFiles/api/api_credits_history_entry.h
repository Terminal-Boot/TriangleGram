#pragma once

class PeerData;

namespace Data {
struct CreditsHistoryEntry;
}

namespace Api {

[[nodiscard]] Data::CreditsHistoryEntry CreditsHistoryEntryFromTL(
	const MTPStarsTransaction &tl,
	not_null<PeerData*> peer);

}
