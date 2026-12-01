CREATE TABLE IF NOT EXISTS peers (
  ip BLOB NOT NULL,
  port INTEGER NOT NULL CHECK (port > 0),
  services INTEGER NOT NULL,
  version INTEGER,
  last_success INTEGER,
  last_tried INTEGER,
  blocks INTEGER,
  total_attempts INTEGER NOT NULL CHECK (total_attempts >= 0),
  total_successes INTEGER NOT NULL CHECK (total_successes >= 0),
  banned INTEGER NOT NULL CHECK (banned IN (0,1)),
  PRIMARY KEY (ip, port)
);
