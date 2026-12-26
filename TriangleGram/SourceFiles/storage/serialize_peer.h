#pragma once

namespace Main {
class Session;
}

namespace Serialize {

int imageLocationSize(const ImageLocation &location);
void writeImageLocation(QDataStream &stream, const ImageLocation &location);

std::optional<ImageLocation> readImageLocation(
	int streamAppVersion,
	QDataStream &stream);

uint32 peerSize(not_null<PeerData*> peer);
void writePeer(QDataStream &stream, not_null<PeerData*> peer);
PeerData *readPeer(
	not_null<Main::Session*> session,
	int streamAppVersion,
	QDataStream &stream);
QString peekUserPhone(int streamAppVersion, QDataStream &stream);

}
