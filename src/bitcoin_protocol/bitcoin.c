#include "bitcoin.h"
#include "database/database.h"
#include "debug/debug.h"
#include "netbase/netbase.h"
#include "protocol.h"
#include "serialization/serialization.h"
#include <stdio.h>

int process_message(int fd, const int network, t_database_manager *database);

// TODO: VERSION_PAYLOAD_LEN for the serialized_payload and message is messed up
// because of the user_agent. Gotta fix the user_agent length problem so
// serialized buffers here hold true size, without stack smashing.
int send_version(int fd, const int network, const unsigned char *peer_ip,
                 int my_port, unsigned char *buf) {
  t_version_payload version_payload;
  t_message message;
  unsigned char serialized_payload[VERSION_PAYLOAD_LEN];
  unsigned char serialized_message[VERSION_PAYLOAD_LEN + 24];
  ssize_t currently_sent = 0;
  size_t bytes_sent = 0;

  version_payload_init(&version_payload, peer_ip, my_port);

  pack_version_payload(serialized_payload, version_payload);
  message_init(&message, "version", network, serialized_payload,
               VERSION_PAYLOAD_LEN);
  pack_message(serialized_message, message, VERSION_PAYLOAD_LEN);
  while (bytes_sent < VERSION_PAYLOAD_LEN + 24) {
    currently_sent = send(fd, serialized_message, VERSION_PAYLOAD_LEN + 24, 0);
    if (currently_sent < 0)
      return -1;
    bytes_sent += currently_sent;
  }
  if (buf != NULL)
    memcpy(buf, serialized_message, VERSION_PAYLOAD_LEN + 24);

  return 0;
}

// Works for any headless message, like verack and getaddr
int send_headless(int fd, const char *cmd, const int network,
                  unsigned char *buf) {
  t_message msg;
  unsigned char serialized_msg[24];
  ssize_t currently_sent = 0;
  size_t bytes_sent = 0;

  message_init(&msg, cmd, network, NULL, 0);
  pack_message(serialized_msg, msg, 0);
  while (bytes_sent < 24) {
    currently_sent = send(fd, serialized_msg, 24, 0);
    if (currently_sent < 0)
      return -1;
    bytes_sent += currently_sent;
  }
  if (buf != NULL)
    memcpy(buf, serialized_msg, 24);

  return 0;
}

int send_ping(int fd, const int network, unsigned char *buf) {
  t_ping_pong_payload ping_payload;
  t_message message;
  unsigned char serialized_payload[PING_PONG_PAYLOAD_LEN];
  unsigned char serialized_message[PING_PONG_PAYLOAD_LEN + 24];
  ssize_t currently_sent = 0;
  size_t bytes_sent = 0;

  ping_payload_init(&ping_payload);
  pack_ping_pong_payload(serialized_payload, ping_payload);
  message_init(&message, "ping", network, serialized_payload,
               PING_PONG_PAYLOAD_LEN);
  pack_message(serialized_message, message, PING_PONG_PAYLOAD_LEN);
  while (bytes_sent < PING_PONG_PAYLOAD_LEN + 24) {
    currently_sent =
        send(fd, serialized_message, PING_PONG_PAYLOAD_LEN + 24, 0);
    if (currently_sent < 0)
      return -1;
    bytes_sent += currently_sent;
  }
  if (buf != NULL)
    memcpy(buf, serialized_message, PING_PONG_PAYLOAD_LEN + 24);

  return 0;
}

int send_pong(int fd, const int network, uint64_t nonce, unsigned char *buf) {
  t_ping_pong_payload pong_payload;
  t_message message;
  unsigned char serialized_payload[PING_PONG_PAYLOAD_LEN];
  unsigned char serialized_message[PING_PONG_PAYLOAD_LEN + 24];
  ssize_t currently_sent = 0;
  size_t bytes_sent = 0;

  pong_payload_init(&pong_payload, nonce);
  pack_ping_pong_payload(serialized_payload, pong_payload);
  message_init(&message, "pong", network, serialized_payload,
               PING_PONG_PAYLOAD_LEN);
  pack_message(serialized_message, message, PING_PONG_PAYLOAD_LEN);
  while (bytes_sent < PING_PONG_PAYLOAD_LEN + 24) {
    currently_sent =
        send(fd, serialized_message, PING_PONG_PAYLOAD_LEN + 24, 0);
    if (currently_sent < 0)
      return -1;
    bytes_sent += currently_sent;
  }
  if (buf != NULL)
    memcpy(buf, serialized_message, PING_PONG_PAYLOAD_LEN + 24);

  return 0;
}

int run(t_seeder_opts *opts, t_database_manager *db, const int network) {
  int socket_fd;
  unsigned char peer_ip[16];
  t_message msg;
  struct addrinfo *res;

  // DNS look up
  res = look_up_host((char *)opts->seed);
  if (res == NULL)
    return 1;

  // print IPs found
  print_addresses(res, (char *)opts->seed, 3);

  // Connect to socket
  if ((socket_fd = connect_socket(res, 3)) == -1) {
    printf("ERROR: connect_socket() failed.\n");
    return 1;
  }

  get_peer_ip(peer_ip, socket_fd);
  printf("Connection established.\n\n");

  // SEND VERSION
  unsigned char serialized_message[350];
  send_version(socket_fd, network, peer_ip, opts->port, serialized_message);

  // Prints deserialized version header
  printf("--------------------\nMessage sent:");
  unpack_message(&msg, serialized_message, 121);
  print_message(&msg);

  memset(&msg, 0, sizeof msg); // clear msg struct
  // process_message(inf fd, const int network, const unsigned char *peer_ip,
  // int my_port, unsigned char *buf);

  process_message(socket_fd, network, db);
  freeaddrinfo(res);

  return socket_fd;
}

int process_ping(t_message msg, int fd, const int network) {
  t_ping_pong_payload ping_payload;
  unsigned char serialized_pong[PING_PONG_PAYLOAD_LEN + 24];
  unpack_ping_pong_payload(&ping_payload, msg.payload, msg.msg_header.size);
  send_pong(fd, network, ping_payload.nonce, serialized_pong);

  // DEBUG / LOGGING
  printf("--------------------\nMessage sent:");
  memset(&msg, 0, sizeof msg); // clear msg struct
  unpack_message(&msg, serialized_pong, PING_PONG_PAYLOAD_LEN + 24);
  print_message(&msg);
  // DEBUG / LOGGING

  return 0;
}

int process_addr(t_message msg, t_database_manager *database) {
  t_addr_payload addr_payload;

  if (unpack_addr_payload(&addr_payload, msg.payload, msg.msg_header.size) == 1)
    return 1;
  if (addr_payload.addr_count == 0)
    return 1;
  for (size_t i = 0; i < addr_payload.addr_count; i++) {
    t_peer peer;
    size_t id;

    id = database->peer_storage->nb_entries;
    peer_init(&peer, addr_payload.addr_array[i]);
    peer_storage_set(database->peer_storage, peer, id);
    peer_map_set(database->peer_map, peer.addr, id);
    untried_stack_push(database->untried_stack, peer.addr);
  }
  // DEBUG / LOGGING
  printf("\nDB_NB_ENTRIES: %d\n", (int)database->peer_storage->nb_entries);
  for (int i = 0; i < 16; i++) {
    printf("%02x ", (unsigned int)database->peer_storage
                        ->storage[database->peer_storage->nb_entries - 1]
                        .addr.ip[i]);
  }
  printf("port=%u\n", (unsigned int)database->peer_storage
                          ->storage[database->peer_storage->nb_entries - 1]
                          .addr.port);
  // DEBUG / LOGGING

  return 0;
}

int process_verack(t_message msg, int fd, const int network) {
  unsigned char serialized_getaddr[24];
  send_headless(fd, "getaddr", network, serialized_getaddr);
  memset(&msg, 0, sizeof msg); // clear msg struct
  // Prints deserialized getaddr
  printf("--------------------\nMessage sent:");
  unpack_message(&msg, serialized_getaddr, 24);
  print_message(&msg);

  return 0;
}

// TODO: Actually read version payload, validate it and add peer to database
int process_version(t_message msg, int fd, const int network) {
  unsigned char serialized_verack[24]; // stored for printing/debug
  send_headless(fd, "verack", network, serialized_verack);

  memset(&msg, 0, sizeof msg); // clear msg struct
  // Prints deserialized verack
  printf("--------------------\nMessage sent:");
  unpack_message(&msg, serialized_verack, 24);
  print_message(&msg);

  return 0;
}

int process_message(int fd, const int network, t_database_manager *database) {
  t_message msg;
  size_t recv_bytes;

  memset(&msg, 0, sizeof msg); // clear msg struct
  recv_bytes = full_read(fd, &msg);
  if (recv_bytes == 1)
    return 1;
  // DEBUG / LOGGING
  printf("--------------------\nMessage received:");
  print_message(&msg);
  // DEBUG / LOGGING

  static const unsigned char PING[12] = "ping";
  static const unsigned char ADDR[12] = "addr";
  static const unsigned char VERACK[12] = "verack";
  static const unsigned char VERSION[12] = "version";
  static const unsigned char INV[12] = "inv";

  if (memcmp(msg.msg_header.command, PING, 12) == 0) {
    process_ping(msg, fd, network);
  } else if (memcmp(msg.msg_header.command, ADDR, 12) == 0) {
    process_addr(msg, database);
  } else if (memcmp(msg.msg_header.command, VERACK, 12) == 0) {
    process_verack(msg, fd, network);
  } else if (memcmp(msg.msg_header.command, VERSION, 12) == 0) {
    process_version(msg, fd, network);
  } else if (memcmp(msg.msg_header.command, INV, 12) == 0)
    return 1;

  return 0;
}
