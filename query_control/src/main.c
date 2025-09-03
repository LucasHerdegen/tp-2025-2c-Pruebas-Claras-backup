#include "main.h"

t_log* logger;
t_config* config;
t_config_query config_query;

int main(int argc, char* argv[])
{
    iniciar_query();

    if (argc != 4)
    {

    }

    return 0;
}

void iniciar_query()
{
    config = config_create("query.config");

    if (!config)
    {
        perror("config_create");
        exit(EXIT_FAILURE);
    }

    config_query.ip_master = config_get_string_value(config, "IP_MASTER");
    config_query.puerto_master = config_get_string_value(config, "PUERTO_MASTER");
    config_query.level = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));

    logger = log_create("query.log", "Query", true, config_query.level);

    if (!logger)
    {
        perror("log_create");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "IP Master: %s", config_query.ip_master);
    log_info(logger, "Puerto Master: %s", config_query.puerto_master);
    log_info(logger, "Log Level: %d", config_query.level);
}