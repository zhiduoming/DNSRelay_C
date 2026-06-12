#include "config.h"
#include "relay.h"

int main(int argc, char **argv)
{
    RelayConfig config;
    int parse_result;

    config_set_defaults(&config);
    parse_result = config_parse(&config, argc, argv);
    if (parse_result != 0) {
        return parse_result < 0 ? 1 : 0;
    }

    return relay_run(&config);
}
