/* record a named USB audio input straight from Core Audio's I/O callback: every buffer, with its own clock's sample times */
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static float buf[44100 * 60 * 2]; static volatile unsigned n; static double lastT = -1; static int gaps; static double lost; static unsigned calls, frames0;
static OSStatus io(AudioObjectID d, const AudioTimeStamp *now, const AudioBufferList *in, const AudioTimeStamp *t, AudioBufferList *o, const AudioTimeStamp *ot, void *u) {
    unsigned f = in->mBuffers[0].mDataByteSize / 8; if (!in->mNumberBuffers) return 0;
    if (lastT >= 0 && t->mSampleTime != lastT) { gaps++; lost += t->mSampleTime - lastT; }
    lastT = t->mSampleTime + f; calls++; frames0 = f;
    if (n + f * 2 < sizeof buf / 4) { memcpy(buf + n, in->mBuffers[0].mData, f * 8); n += f * 2; } return 0; }
int main(int c, char **v) {
    AudioObjectID ids[64], dev = 0; UInt32 s = sizeof ids; AudioObjectPropertyAddress a = {kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, 0};
    AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, 0, &s, ids);
    for (unsigned i = 0; i < s / 4; i++) { CFStringRef nm = 0; UInt32 z = sizeof nm; char b[128] = ""; AudioObjectPropertyAddress q = {kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal, 0}, st = {kAudioDevicePropertyStreams, kAudioObjectPropertyScopeInput, 0}; UInt32 sz = 0;
        AudioObjectGetPropertyData(ids[i], &q, 0, 0, &z, &nm); if (nm) CFStringGetCString(nm, b, 128, kCFStringEncodingUTF8); AudioObjectGetPropertyDataSize(ids[i], &st, 0, 0, &sz); if (!strcmp(b, v[1]) && sz) dev = ids[i]; }
    if (!dev) { puts("device not found"); return 1; }
    AudioDeviceIOProcID p; if (AudioDeviceCreateIOProcID(dev, io, 0, &p) || AudioDeviceStart(dev, p)) { puts("cannot start"); return 1; }
    sleep(atoi(v[3])); AudioDeviceStop(dev, p); FILE *f = fopen(v[2], "wb"); fwrite(buf, 4, n, f); fclose(f);
    printf("callbacks %u of %u frames, %.2f s, discontinuities %d (%.0f samples)\n", calls, frames0, n / 2 / 44100.0, gaps, lost); return 0; }
