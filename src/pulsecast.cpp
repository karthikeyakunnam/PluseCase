#include <sys/wait.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

namespace {
void usage(const char* name) {
  std::fprintf(stderr,
               "PulseCast - real-time media transport engine\n\n"
               "usage:\n"
               "  %s send --input FILE [--host IP] [--port P] [--codec pcm|ulaw|adpcm] [--frame-ms 10|20|40]\n"
               "  %s receive --output FILE [--bind IP] [--port P] [--frame-ms 10|20|40] [--no-plc] [--metrics-file FILE]\n"
               "  %s benchmark [benchmark options]\n"
               "  %s network-test [impairment options]\n"
               "  %s control-server [--bind IP] [--port P]\n"
               "  %s control-client --host IP --port P [--codec NAME]\n"
               "  %s stats --file metrics.json\n",
               name, name, name, name, name, name, name);
}

std::string sibling(const char* argv0, const char* name) {
  std::string path = argv0;
  const size_t slash = path.find_last_of('/');
  if (slash == std::string::npos) return name;
  return path.substr(0, slash + 1) + name;
}

int run_sibling(const std::string& path, const std::vector<std::string>& args) {
  std::vector<char*> argv;
  argv.reserve(args.size() + 1);
  for (const std::string& arg : args) argv.push_back(const_cast<char*>(arg.c_str()));
  argv.push_back(nullptr);
  pid_t child = ::fork();
  if (child < 0) { std::perror("fork"); return 1; }
  if (child == 0) {
    ::execv(path.c_str(), argv.data());
    std::perror(path.c_str());
    _exit(127);
  }
  int status = 0;
  if (::waitpid(child, &status, 0) < 0) { std::perror("waitpid"); return 1; }
  return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) { usage(argv[0]); return 1; }
  const std::string command = argv[1];

  if (command == "stats") {
    std::string path;
    for (int i = 2; i < argc; ++i) {
      if (std::string(argv[i]) == "--file" && i + 1 < argc) path = argv[++i];
      else { usage(argv[0]); return 1; }
    }
    if (path.empty()) { usage(argv[0]); return 1; }
    std::ifstream file(path);
    if (!file) { std::perror(path.c_str()); return 1; }
    std::printf("================ PULSECAST STATS ================\n");
    std::string line;
    while (std::getline(file, line)) std::printf("%s\n", line.c_str());
    std::printf("===================================================\n");
    return 0;
  }

  std::string target;
  std::vector<std::string> forwarded;
  if (command == "send") {
    target = sibling(argv[0], "rtp_sender");
    std::string input;
    for (int i = 2; i < argc; ++i) {
      const std::string arg = argv[i];
      if (arg == "--input" && i + 1 < argc) input = argv[++i];
      else if (arg == "--frame-ms" && i + 1 < argc) {
        forwarded.push_back(arg);
        forwarded.push_back(argv[++i]);
      } else if (arg == "--host" || arg == "--port" || arg == "--codec") {
        if (i + 1 >= argc) { usage(argv[0]); return 1; }
        forwarded.push_back(arg);
        forwarded.push_back(argv[++i]);
      } else { usage(argv[0]); return 1; }
    }
    if (input.empty()) { usage(argv[0]); return 1; }
    forwarded.insert(forwarded.begin(), input);
  } else if (command == "receive") {
    target = sibling(argv[0], "rtp_receiver");
    std::string output;
    for (int i = 2; i < argc; ++i) {
      const std::string arg = argv[i];
      if (arg == "--output" && i + 1 < argc) output = argv[++i];
      else if (arg == "--bind" && i + 1 < argc) {
        const std::string bind = argv[++i];
        if (bind != "0.0.0.0" && bind != "127.0.0.1") {
          std::fprintf(stderr, "receiver currently supports IPv4 wildcard/loopback bind\n");
          return 1;
        }
      } else if (arg == "--port" || arg == "--idle-timeout-ms" || arg == "--metrics-file" ||
                 arg == "--frame-ms") {
        if (i + 1 >= argc) { usage(argv[0]); return 1; }
        forwarded.push_back(arg);
        forwarded.push_back(argv[++i]);
      } else if (arg == "--no-plc" || arg == "--collect-stats") forwarded.push_back(arg);
      else { usage(argv[0]); return 1; }
    }
    if (output.empty()) { usage(argv[0]); return 1; }
    forwarded.insert(forwarded.begin(), output);
  } else if (command == "network-test") {
    target = sibling(argv[0], "impair");
    for (int i = 2; i < argc; ++i) forwarded.emplace_back(argv[i]);
  } else if (command == "benchmark") {
    target = sibling(argv[0], "pulsecast_benchmark");
    for (int i = 2; i < argc; ++i) forwarded.emplace_back(argv[i]);
  } else if (command == "control-server") {
    target = sibling(argv[0], "pulsecast_control_server");
    for (int i = 2; i < argc; ++i) forwarded.emplace_back(argv[i]);
  } else if (command == "control-client") {
    target = sibling(argv[0], "pulsecast_control_client");
    for (int i = 2; i < argc; ++i) forwarded.emplace_back(argv[i]);
  } else {
    usage(argv[0]);
    return 1;
  }

  forwarded.insert(forwarded.begin(), target);
  return run_sibling(target, forwarded);
}
