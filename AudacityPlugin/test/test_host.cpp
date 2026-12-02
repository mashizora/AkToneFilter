// Minimal LV2 host for tests: loads the plugin binary directly and runs a raw
// float32 file through it using irregular block sizes (like a real host).
//
// usage: test_host <plugin.so> <sample-rate> <mix> <in.f32> <out.f32>
// prints the reported latency on stdout.

#include <lv2/core/lv2.h>

#include <dlfcn.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <random>
#include <vector>

int main(int argc, char **argv)
{
    if (argc != 6)
    {
        std::fprintf(stderr, "usage: %s <plugin> <rate> <mix> <in.f32> <out.f32>\n", argv[0]);
        return 2;
    }

    void *lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib)
    {
        std::fprintf(stderr, "dlopen: %s\n", dlerror());
        return 1;
    }
    auto getDescriptor = reinterpret_cast<LV2_Descriptor_Function>(dlsym(lib, "lv2_descriptor"));
    if (!getDescriptor || !getDescriptor(0) || getDescriptor(1))
    {
        std::fprintf(stderr, "bad lv2_descriptor\n");
        return 1;
    }
    const LV2_Descriptor *desc = getDescriptor(0);

    const double rate = std::atof(argv[2]);
    float mix = static_cast<float>(std::atof(argv[3]));
    float latency = -1.0f;

    std::ifstream inFile(argv[4], std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(inFile)), {});
    std::vector<float> signal(bytes.size() / sizeof(float));
    std::memcpy(signal.data(), bytes.data(), signal.size() * sizeof(float));
    std::vector<float> output(signal.size());

    LV2_Handle h = desc->instantiate(desc, rate, "", nullptr);
    if (!h)
        return 1;
    desc->connect_port(h, 2, &mix);
    desc->connect_port(h, 3, &latency);
    desc->activate(h);

    std::mt19937 rng(1234);
    std::uniform_int_distribution<size_t> blockDist(1, 3000);
    std::vector<float> scratchIn, scratchOut;
    size_t done = 0;
    bool inPlace = false;
    while (done < signal.size())
    {
        size_t n = std::min(blockDist(rng), signal.size() - done);
        if (inPlace)
        {
            // Host passes the same buffer for input and output.
            std::memcpy(output.data() + done, signal.data() + done, n * sizeof(float));
            desc->connect_port(h, 0, output.data() + done);
            desc->connect_port(h, 1, output.data() + done);
            desc->run(h, static_cast<uint32_t>(n));
        }
        else
        {
            scratchIn.assign(signal.begin() + done, signal.begin() + done + n);
            scratchOut.assign(n, 0.0f);
            desc->connect_port(h, 0, scratchIn.data());
            desc->connect_port(h, 1, scratchOut.data());
            desc->run(h, static_cast<uint32_t>(n));
            std::memcpy(output.data() + done, scratchOut.data(), n * sizeof(float));
        }
        inPlace = !inPlace;
        done += n;
    }

    desc->deactivate(h);
    desc->cleanup(h);
    dlclose(lib);

    std::ofstream outFile(argv[5], std::ios::binary);
    outFile.write(reinterpret_cast<const char *>(output.data()), output.size() * sizeof(float));
    std::printf("%d\n", static_cast<int>(latency));
    return 0;
}
