#include "gassim.hh"
#include <filesystem>

namespace fs = std::filesystem;

namespace {
bool ParseInt(const char* text, int& value) {
    try {
        std::size_t pos = 0;
        const std::string raw(text);
        value = std::stoi(raw, &pos);
        return pos == raw.size();
    } catch (...) {
        return false;
    }
}

bool ParseDouble(const char* text, double& value) {
    try {
        std::size_t pos = 0;
        const std::string raw(text);
        value = std::stod(raw, &pos);
        return pos == raw.size();
    } catch (...) {
        return false;
    }
}
}  // namespace

int main(int argc, char * argv[]) 
{
    int height = 0;
    double pressure = 0.;
    double temperature = 0.;
    int nEvents = 100000;
    std::string outputRoot = "output";

    if (argc < 4 || argc > 6) 
    {
        std::cerr << "Usage: " << argv[0]
                  << " <height> <pressure> <temperature> [n_events] [output_root]" << std::endl;
        return 1;
    }

    if (!ParseInt(argv[1], height) || !ParseDouble(argv[2], pressure) || !ParseDouble(argv[3], temperature))
    {
        std::cerr << "Invalid numeric arguments for height / pressure / temperature." << std::endl;
        return 1;
    }

    if (argc >= 5 && !ParseInt(argv[4], nEvents)) {
        std::cerr << "Invalid n_events argument." << std::endl;
        return 1;
    }
    if (argc == 6) {
        outputRoot = argv[5];
    }
    if (nEvents <= 0) {
        std::cerr << "n_events must be > 0." << std::endl;
        return 1;
    }

    const fs::path lxeDir = fs::path(outputRoot) / "LXe_track";
    const fs::path gxeDir = fs::path(outputRoot) / "GXe_track";
    std::error_code ec;
    fs::create_directories(lxeDir, ec);
    if (ec) {
        std::cerr << "Failed to create output directory: " << lxeDir << " - " << ec.message() << std::endl;
        return 2;
    }
    fs::create_directories(gxeDir, ec);
    if (ec) {
        std::cerr << "Failed to create output directory: " << gxeDir << " - " << ec.message() << std::endl;
        return 2;
    }

    gassim g(height, pressure, temperature);
    // auto g = new gassim(40,1.60,172);

    for(int MCitr = 0; MCitr < nEvents ;MCitr++)
    {
        const fs::path lxePath = lxeDir / ("track_" + std::to_string(height) + "_" + std::to_string(MCitr) + ".dat");
        trackfile.open(lxePath, std::ios::out | std::ios::trunc);
        if (!trackfile.is_open()) {
            std::cerr << "Failed to open output file: " << lxePath << std::endl;
            return 3;
        }
        g.LXerun(distrib_1(gen),distrib_2(gen),distrib_3(gen));
        trackfile.close();

        const fs::path gxePath = gxeDir / ("track_" + std::to_string(height) + "_" + std::to_string(MCitr) + ".dat");
        trackfile.open(gxePath, std::ios::out | std::ios::trunc);
        if (!trackfile.is_open()) {
            std::cerr << "Failed to open output file: " << gxePath << std::endl;
            return 3;
        }
        g.GXerun();
        trackfile.close();
    }
  return 0;
}
