from pathlib import Path
import argparse
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--libraries', type=Path, required=True)
parser.add_argument('--scratch', type=Path, required=True)
args = parser.parse_args()
source = Path(__file__).resolve().parents[2] / 'SourceFiles'
utility = (source / 'ffmpeg/ffmpeg_utility.cpp').read_text()
generator = (source / 'ffmpeg/ffmpeg_frame_generator.cpp').read_text()


def function(text, signature):
    start = text.index(signature)
    opening = text.index('{', start)
    depth = 1
    end = opening + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


code = r'''
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
extern "C" {
#include <libavformat/avformat.h>
#include <libavutil/mathematics.h>
}
namespace crl { using time = int64_t; }
constexpr auto kTimeUnknown = std::numeric_limits<crl::time>::min();
void Check(bool value) { if (!value) std::abort(); }
'''
for signature in ['crl::time PtsToTime(', 'crl::time PtsToTimeCeil(', 'int64_t TimeToPts(']:
    code += function(utility, signature) + '\n'
code += r'''
struct Impl {
    AVFormatContext *_format;
    int _streamId = 0;
    crl::time _framePosition = 0;
    int _nextFrameDelay = 0;
    int _currentFrameDelay = 0;
    struct Next { std::shared_ptr<AVFrame> frame; crl::time position = 0; int duration = 0; } _next;
    void resolveNextFrameTiming();
};
'''
code += function(generator, 'void FrameGenerator::Impl::resolveNextFrameTiming()').replace('FrameGenerator::Impl::', 'Impl::')
code += r'''
int main() {
    Check(PtsToTime(30, {1, 30}) == 1000);
    Check(PtsToTime(1, {1, 30}) == 33);
    Check(PtsToTimeCeil(1, {1, 30}) == 34);
    Check(TimeToPts(1000, {1, 30}) == 30);
    Check(PtsToTime(AV_NOPTS_VALUE, {1, 30}) == kTimeUnknown);
    Check(PtsToTime(INT64_MAX, {INT_MAX, 1}) == kTimeUnknown);
    Check(TimeToPts(INT64_MAX, {1, INT_MAX}) == AV_NOPTS_VALUE);
    for (const auto base : {AVRational{0, 1}, AVRational{1, 0}, AVRational{-1, 1}, AVRational{1, -1}}) {
        Check(PtsToTime(1, base) == kTimeUnknown);
        Check(TimeToPts(1, base) == AV_NOPTS_VALUE);
    }
    AVStream stream{};
    stream.time_base = {1, 1000};
    auto pointer = &stream;
    AVFormatContext format{};
    format.streams = &pointer;
    for (const auto pts : {int64_t(33), int64_t(-1), AV_NOPTS_VALUE, INT64_MAX}) {
        Impl value{&format};
        value._next.frame = std::make_shared<AVFrame>();
        value._next.frame->pts = pts;
        value._next.frame->duration = 33;
        value.resolveNextFrameTiming();
        Check(!value._next.frame || (value._framePosition >= 0 && value._currentFrameDelay >= 0));
    }
    Impl value{&format};
    value._framePosition = INT64_MAX - 1;
    value._nextFrameDelay = 100;
    value._next.frame = std::make_shared<AVFrame>();
    value.resolveNextFrameTiming();
    Check(!value._next.frame);
    std::puts("PASS actual FFmpeg timestamp conversions and frame timing at sentinel/overflow boundaries");
}
'''
scratch = Path(tempfile.mkdtemp(prefix='media-timing-', dir=args.scratch))
(scratch / 'test.cpp').write_text(code)
subprocess.run(['cl', '/nologo', '/std:c++20', '/EHsc', '/MT', '/DNOMINMAX',
                '/I' + str(args.libraries / 'ffmpeg'), 'test.cpp', '/link',
                str(args.libraries / 'ffmpeg/libavutil/avutil.lib'), 'bcrypt.lib'], cwd=scratch, check=True)
subprocess.run([str(scratch / 'test.exe')], cwd=scratch, check=True, timeout=20)
