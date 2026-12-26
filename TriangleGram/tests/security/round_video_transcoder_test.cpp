#include "trianglegram/features/round_video.cpp"
#include <QtCore/QCoreApplication>
#include <cstdio>
#include <cstdlib>
#include <cstring>

void CheckAt(bool value, int line) {
	if (!value) {
		fprintf(stderr, "Round video assertion failed at line %d\n", line);
		std::exit(1);
	}
}
#define Check(value) CheckAt(bool(value), __LINE__)

void EncodeFixture(AVCodecContext *codec, AVStream *stream, AVFormatContext *format, AVFrame *frame) {
	Check(avcodec_send_frame(codec, frame) >= 0);
	auto packet = FFmpeg::Packet();
	while (avcodec_receive_packet(codec, &packet.fields()) >= 0) {
		av_packet_rescale_ts(&packet.fields(), codec->time_base, stream->time_base);
		packet.fields().stream_index = stream->index;
		Check(av_interleaved_write_frame(format, &packet.fields()) >= 0);
		av_packet_unref(&packet.fields());
	}
}

void MakeFixture(const QString &path) {
	auto output = FFmpeg::WriteBytesWrap();
	auto format = FFmpeg::MakeWriteFormatPointer(&output, nullptr,
		&FFmpeg::WriteBytesWrap::Write, &FFmpeg::WriteBytesWrap::Seek, "mp4");
	Check(format);
	const auto videoCodec = avcodec_find_encoder_by_name("libopenh264");
	const auto audioCodec = avcodec_find_encoder(AV_CODEC_ID_AAC);
	Check(videoCodec && audioCodec);
	auto video = FFmpeg::CodecPointer(avcodec_alloc_context3(videoCodec));
	auto audio = FFmpeg::CodecPointer(avcodec_alloc_context3(audioCodec));
	Check(video && audio);
	video->width = 320;
	video->height = 240;
	video->pix_fmt = AV_PIX_FMT_YUV420P;
	video->time_base = { 1, 30 };
	video->framerate = { 30, 1 };
	video->bit_rate = 256000;
	audio->sample_fmt = AV_SAMPLE_FMT_FLTP;
	audio->sample_rate = 48000;
	audio->ch_layout = AV_CHANNEL_LAYOUT_MONO;
	audio->time_base = { 1, 48000 };
	audio->bit_rate = 64000;
	if (format->oformat->flags & AVFMT_GLOBALHEADER) {
		video->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
		audio->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
	}
	Check(avcodec_open2(video.get(), videoCodec, nullptr) >= 0);
	Check(avcodec_open2(audio.get(), audioCodec, nullptr) >= 0);
	const auto vs = avformat_new_stream(format.get(), videoCodec);
	const auto as = avformat_new_stream(format.get(), audioCodec);
	Check(vs && as);
	vs->time_base = video->time_base;
	as->time_base = audio->time_base;
	Check(avcodec_parameters_from_context(vs->codecpar, video.get()) >= 0);
	Check(avcodec_parameters_from_context(as->codecpar, audio.get()) >= 0);
	Check(avformat_write_header(format.get(), nullptr) >= 0);
	auto vf = FFmpeg::MakeFramePointer();
	vf->format = AV_PIX_FMT_YUV420P;
	vf->width = 320;
	vf->height = 240;
	Check(av_frame_get_buffer(vf.get(), 0) >= 0);
	auto af = FFmpeg::MakeFramePointer();
	af->format = audio->sample_fmt;
	af->sample_rate = audio->sample_rate;
	af->nb_samples = audio->frame_size;
	Check(av_channel_layout_copy(&af->ch_layout, &audio->ch_layout) >= 0);
	Check(av_frame_get_buffer(af.get(), 0) >= 0);
	int64_t samples = 0;
	for (auto i = 0; i != 60; ++i) {
		Check(av_frame_make_writable(vf.get()) >= 0);
		for (auto y = 0; y != 240; ++y) std::memset(vf->data[0] + y * vf->linesize[0], 90, 320);
		for (auto y = 0; y != 120; ++y) {
			std::memset(vf->data[1] + y * vf->linesize[1], 90, 80);
			std::memset(vf->data[1] + y * vf->linesize[1] + 80, 240, 80);
			std::memset(vf->data[2] + y * vf->linesize[2], 240, 80);
			std::memset(vf->data[2] + y * vf->linesize[2] + 80, 90, 80);
		}
		vf->pts = i;
		EncodeFixture(video.get(), vs, format.get(), vf.get());
		while (samples + af->nb_samples <= (i + 1) * 48000 / 30) {
			Check(av_frame_make_writable(af.get()) >= 0);
			auto data = reinterpret_cast<float*>(af->data[0]);
			for (auto j = 0; j != af->nb_samples; ++j) data[j] = .05f * std::sin((samples + j) * 440. * 6.283185307 / 48000.);
			af->pts = samples;
			samples += af->nb_samples;
			EncodeFixture(audio.get(), as, format.get(), af.get());
		}
	}
	EncodeFixture(video.get(), vs, format.get(), nullptr);
	EncodeFixture(audio.get(), as, format.get(), nullptr);
	Check(av_write_trailer(format.get()) >= 0);
	format = nullptr;
	auto file = QFile(path);
	Check(file.open(QIODevice::WriteOnly) && file.write(output.content) == output.content.size());
}

int main(int argc, char *argv[]) {
	QCoreApplication application(argc, argv);
	Check(Core::Application::Instance == nullptr);
	using TriangleGram::RoundVideo::Transcoder;
	const auto input = QDir::current().absoluteFilePath("fixture.mp4");
	MakeFixture(input);
	{
		auto preview = Transcoder(input);
		Check(preview.valid());
		Check(preview.firstFrame().size() == QSize(320, 240));
	}
	for (const auto right : { false, true }) {
		auto encoder = Transcoder(input);
		auto result = encoder.run(QRectF(right ? .625 : 0., .25, .5, .5));
		Check(!result.content.isEmpty() && result.content.size() <= 32 * 1024 * 1024);
		Check(result.duration >= 1900 && result.duration <= 2100);
		auto bytes = FFmpeg::ReadBytesWrap();
		bytes.size = result.content.size();
		bytes.data = reinterpret_cast<const uchar*>(result.content.constData());
		auto format = FFmpeg::MakeFormatPointer(&bytes, &FFmpeg::ReadBytesWrap::Read, nullptr, &FFmpeg::ReadBytesWrap::Seek);
		Check(format && avformat_find_stream_info(format.get(), nullptr) >= 0);
		const auto video = av_find_best_stream(format.get(), AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
		const auto audio = av_find_best_stream(format.get(), AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
		Check(video >= 0 && audio >= 0);
		const auto parameters = format->streams[video]->codecpar;
		Check(parameters->width == 400 && parameters->height == 400 && parameters->codec_id == AV_CODEC_ID_H264);
		Check(format->streams[audio]->codecpar->codec_id == AV_CODEC_ID_AAC);
		format = nullptr;
		const auto output = QDir::current().absoluteFilePath(right ? "right.mp4" : "left.mp4");
		{
			auto file = QFile(output);
			Check(file.open(QIODevice::WriteOnly) && file.write(result.content) == result.content.size());
		}
		auto decoder = Transcoder(output);
		const auto frame = decoder.firstFrame();
		Check(frame.size() == QSize(400, 400));
		const auto center = frame.pixelColor(200, 200);
		Check(right ? center.blue() > center.red() + 100 : center.red() > center.blue() + 100);
	}
	Check(!Transcoder("missing.mp4").valid());
	Check(Transcoder(input).run(QRectF(2., 0., .5, .5)).content.isEmpty());
	Check(Transcoder(input).run(QRectF(0., 0., std::nan(""), .5)).content.isEmpty());
	puts("PASS actual H264/AAC round-video encode/decode, preview, crop colors, square size, audio and invalid inputs");
}
