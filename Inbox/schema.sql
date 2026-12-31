CREATE TABLE IF NOT EXISTS permits (
  digest TEXT NOT NULL PRIMARY KEY CHECK(length(digest)=64),
  cohort TEXT NOT NULL CHECK(cohort IN ('guest','script','owner')),
  build TEXT NOT NULL CHECK(length(build)=64),
  layout TEXT NOT NULL CHECK(length(layout)=8),
  valid_until INTEGER NOT NULL,
  run TEXT UNIQUE CHECK(length(run)=32),
  pace INTEGER,
  watch INTEGER,
  opened INTEGER,
  CHECK ((run IS NULL AND opened IS NULL) OR
         (run IS NOT NULL AND opened IS NOT NULL AND pace IN (0,1,2,3) AND watch IN (0,1)))
);
CREATE TABLE IF NOT EXISTS packets (
  run TEXT NOT NULL REFERENCES permits(run),
  seq INTEGER NOT NULL CHECK(seq BETWEEN 0 AND 899),
  last_ms INTEGER NOT NULL,
  done INTEGER NOT NULL CHECK(done IN (0,1)),
  body TEXT NOT NULL,
  received INTEGER NOT NULL DEFAULT (unixepoch()),
  PRIMARY KEY(run,seq)
);
CREATE VIEW IF NOT EXISTS playtest_reports AS
SELECT p.run, p.cohort, p.build, p.layout, p.pace, p.watch, p.opened,
       k.seq, k.last_ms, k.done, k.body, k.received
FROM permits p JOIN packets k ON p.run=k.run;
