#include "bitcoin_protocol/bitcoin.h"
#include "database/database.h"
#include <getopt.h>
#include <stdio.h>

void cli_parsing(t_seeder_opts *opts, int argc, char **argv) {
  static const char *help =
      "Bitcoin-seeder (In C)\n"
      "Options:\n"
      "-s <seed>      Seed node to collect peers from (replaces default)\n"
      "-t <threads>   Number of crawlers to run in parallel (default 96)\n"
      "-l <path>      Path to logfile\n"
      "-?, --help     Shows this text\n"
      "\n";

  bool show_help = false;

  while (1) {
    static struct option long_options[] = {
        {"seed", required_argument, 0, 's'},
        {"port", required_argument, 0, 'p'},
        {"threads", required_argument, 0, 't'},
        {"logfile", required_argument, 0, 'l'},
        {"help", no_argument, 0, 'h'}};
    int option_index = 0;
    int c = getopt_long(argc, argv, "s:p:t:l:h", long_options, &option_index);
    if (c == -1)
      break;
    switch (c) {
    case 's': {
      opts->seed = optarg;
      break;
    }
    case 'p': {
      opts->port = atoi(optarg);
      break;
    }
    case 't': {
      // if (atoi(optarg) <= 0) {
      //
      //}
      opts->threads = atoi(optarg);
      break;
    }
    // case 'l': {
    //
    // break;
    //}
    case 'h': {
      show_help = true;
      break;
    }
    case '?': {
      show_help = true;
      break;
    }
    }
    if (show_help) {
      printf("%s", help);
      exit(0);
    }
  }
}

int main(int argc, char **argv) {
  t_seeder_opts opts;
  t_database_manager database;
  int fd;

  db_manager_init(&database);
  opts.port = 8333;
  opts.seed = "seed.bitcoin.sipa.be";
  // opts.logfile
  opts.threads = 96;

  cli_parsing(&opts, argc, argv);
  fd = run(&opts, &database, main_net);

  // Listen for new messages and send get_addr
  while (1) {
    if (process_message(fd, main_net, &database) == 1)
      break;
  }

  if (database_dump(database.database, &database) == 1)
    printf("SQLITE_DUMP ERROR");

  // Connection was closed! Free and return
  printf("\nConnection closed.\n");
  db_manager_destroy(&database);

  return 0;
}
