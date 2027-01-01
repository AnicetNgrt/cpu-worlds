// Add the ridge cloud volume to a forecast. The weather cells already select
// their kinds and the base atlas has eight reusable volume records. Preserve
// those records and the full weather map byte for byte.
#include "../simulate/near_volume.hpp"

int main(int argc, char** argv) {
    if (argc != 4) return fprintf(stderr, "add_layer forecast.near layer.sky result.near\n"), 2;
    NearHead head{};
    FILE* input = fopen(argv[1], "rb");
    if (!input) return perror(argv[1]), 1;
    if (fread(&head, sizeof head, 1, input) != 1 || memcmp(head.magic, NearHead{}.magic, 8)
        || head.weather != 1024 || head.kinds != KINDS_ || head.kind[LAYER].n
        || head.map < int64_t(sizeof head) || head.map > (1LL << 30)
        || head.bytes != head.map + 6LL * head.weather * head.weather * int64_t(sizeof(NearPlace)))
        return fprintf(stderr, "expected a Pelagos forecast with a free layer slot\n"), 1;
    std::vector<uint8_t> data(size_t(head.bytes));
    rewind(input);
    if (fread(data.data(), 1, data.size(), input) != data.size() || fgetc(input) != EOF
        || ferror(input) || fclose(input))
        return fprintf(stderr, "inconsistent atlas length\n"), 1;

    const SkyTile tile = SkyTile::read(argv[2]);
    const auto& t = tile.head;
    if (t.n != 256 || t.wider != SkyTile::WIDER || t.m < t.wider || t.m % t.wider
        || !(t.cover > 0 && t.most > 0 && t.top > t.base && t.wide > 0 && t.step > 0))
        return fprintf(stderr, "invalid or empty layer\n"), 1;
    Out out{fopen(argv[3], "wbx")};
    if (!out.f) return perror(argv[3]), 1;
    const auto old = size_t(head.map);
    out.put(data.data(), old);
    std::vector<double> histogram;
    double depth = 0;
    packVolume(out, head, LAYER, tile, histogram, depth);
    out.even();
    head.map = out.at;
    out.put(data.data() + old, data.size() - old);
    head.bytes = out.at;
    if (fseek(out.f, 0, SEEK_SET) || fwrite(&head, sizeof head, 1, out.f) != 1 || fclose(out.f))
        return perror(argv[3]), 1;
}
