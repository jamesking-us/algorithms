// File leases with heartbeats: before editing a file an agent claims a lease on it. A lease has an owner
// and an expiry time; the owner pushes the expiry back with a heartbeat, and anyone else who wants the
// file waits. A lease that is not renewed expires and passes to the next in line, so a crashed owner
// cannot block the file for ever. Every grant also raises the file's fencing number, and a write must
// carry the number of the grant it was made under: a write from an owner whose lease has since been given
// to another carries an old number and is rejected. The agents are a script of timed actions.
#include "algoviz/topic.h"

enum { OWNER = 0, EXPIRES = 1, FENCING = 2, CONTENT = 3 };  // the columns of the files table

// The lease service and the file store behind it. Tables with one entry per agent and file are flat
// arrays indexed agent * file_count + file.
typedef struct {
  AvGrid *files;
  AvGrid *timeline;
  AvTracer *t;
  const char *const *agents;
  const char *const *names;
  int file_count;
  const int *rows;  // each agent and file's row of the timeline
  int ttl;          // a lease lasts `ttl` without a heartbeat
  bool fencing;     // whether the store checks the fencing number of a write
  int *owner;
  int *expires;
  int *grants;  // the file's fencing number: how many times it has been granted
  int *content;
  AvInts *waiting;
  // What each agent believes about each file: that it holds the lease, under which grant, and what the
  // file contained when it last read or wrote it.
  bool *believes;
  int *token;
  int *copy;
  int lost_updates;
} Leases;

static void show(Leases *leases, int agent, int file, int time, const char *text, const char *state) {
  const int row = leases->rows[agent * leases->file_count + file];
  av_grid_set_text(leases->timeline, row, time, text);
  if (state[0] != '\0') av_grid_mark(leases->timeline, row, time, state);
}

static void grant(Leases *leases, int agent, int file, int now) {
  const int af = agent * leases->file_count + file;
  leases->owner[file] = agent;
  leases->expires[file] = now + leases->ttl;
  leases->grants[file]++;
  av_grid_set_text(leases->files, file, OWNER, leases->agents[agent]);
  av_grid_set(leases->files, file, EXPIRES, leases->expires[file]);
  av_grid_set(leases->files, file, FENCING, leases->grants[file]);
  leases->believes[af] = true;
  leases->token[af] = leases->grants[file];
  leases->copy[af] = leases->content[file];  // the new owner reads the file
  show(leases, agent, file, now, "get", "done");
}

// The file is free: the first agent waiting for it, if any, gets the lease.
static void pass_on(Leases *leases, int file, int now) {
  leases->owner[file] = -1;
  AvInts *waiting = &leases->waiting[file];
  if (waiting->len > 0) {
    const int next = waiting->items[0];
    av_remove(waiting, 0);
    grant(leases, next, file, now);
  } else {
    av_grid_set_text(leases->files, file, OWNER, "-");
    av_grid_clear(leases->files, file, EXPIRES);
  }
}

// Take back every lease whose time ran out at or before `now`, and pass each on at that time.
static void expire(Leases *leases, int now) {
  for (int file = 0; file < leases->file_count; file++) {
    while (leases->owner[file] >= 0 && leases->expires[file] <= now) {
      const int at = leases->expires[file];
      const int late = leases->owner[file];
      av_set(leases->t, "time", av_int(at));
      show(leases, late, file, at, "exp", "visited");
      pass_on(leases, file, at);
      const char *heir = leases->owner[file] >= 0
                             ? av_format("it passes to %s, who was waiting", leases->agents[leases->owner[file]])
                             : "the file is free";
      av_notef(leases->t, "No heartbeat from %s: its lease on %s runs out at time %d and %s", leases->agents[late],
               leases->names[file], at, heir);
    }
  }
}

// A heartbeat: the owner says it is still alive, and the expiry moves back.
static void renew(Leases *leases, int agent, int file, int now) {
  if (leases->owner[file] != agent) {
    leases->believes[agent * leases->file_count + file] = false;
    show(leases, agent, file, now, "hb", "rejected");
    return;
  }
  leases->expires[file] = now + leases->ttl;
  av_grid_set(leases->files, file, EXPIRES, leases->expires[file]);
  show(leases, agent, file, now, "hb", "");
}

static void claim(Leases *leases, int agent, int file, int now) {
  if (leases->owner[file] < 0) {
    grant(leases, agent, file, now);
  } else if (leases->owner[file] == agent) {
    renew(leases, agent, file, now);
  } else {
    leases->believes[agent * leases->file_count + file] = false;  // it can see that someone else holds the lease
    if (!av_ints_contains(&leases->waiting[file], agent)) av_push(&leases->waiting[file], agent);
    show(leases, agent, file, now, "wait", "frontier");
  }
}

// The agent adds `add` to its copy of the file and writes the result. Return whether the store took
// the write.
static bool write_file(Leases *leases, int agent, int file, int now, int add) {
  const int af = agent * leases->file_count + file;
  if (!leases->believes[af]) {  // an agent that knows it has no lease does not write
    show(leases, agent, file, now, "skip", "");
    return false;
  }
  if (leases->fencing && leases->token[af] < leases->grants[file]) {
    leases->believes[af] = false;
    show(leases, agent, file, now, "wr", "rejected");
    av_notef(leases->t, "%s writes under grant %d, but %s is at grant %d: the store rejects the stale write",
             leases->agents[agent], leases->token[af], leases->names[file], leases->grants[file]);
    return false;
  }
  const int value = leases->copy[af] + add;
  const bool overwritten = leases->content[file] != leases->copy[af];  // someone wrote since this agent read
  leases->content[file] = value;
  leases->copy[af] = value;
  av_grid_set(leases->files, file, CONTENT, value);
  show(leases, agent, file, now, "wr", "done");
  if (overwritten) {
    leases->lost_updates++;
    av_grid_mark(leases->files, file, CONTENT, "target");
    av_notef(leases->t,
             "%s still believes it holds the lease and writes over a newer version of %s: the other agent's update is "
             "lost",
             leases->agents[agent], leases->names[file]);
  }
  return true;
}

static void release(Leases *leases, int agent, int file, int now) {
  leases->believes[agent * leases->file_count + file] = false;
  show(leases, agent, file, now, "rel", "");
  if (leases->owner[file] == agent) pass_on(leases, file, now);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Granted or accepted");
  av_legend(t, "frontier", "Waiting");
  av_legend(t, "visited", "Lease expired");
  av_legend(t, "rejected", "Rejected");
  av_legend(t, "target", "Lost update");
  const AvJson *agent_list = av_get(input, "agents");
  const AvJson *file_list = av_get(input, "files");
  const int agent_count = av_len(agent_list);
  const int file_count = av_len(file_list);
  const char **agents = av_as_strs(agent_list);
  const char **names = av_as_strs(file_list);
  const int *content = av_as_ints(av_get(input, "content"));
  const int until = (int)av_get_int(input, "until");
  // One row of the timeline for every agent and file that meet in the script, in order of appearance.
  int *rows = AV_NEW(int, agent_count * file_count);
  for (int k = 0; k < agent_count * file_count; k++) rows[k] = -1;
  AvStrs labels = {0};
  const AvJson *events = av_get(input, "events");
  for (int e = 0; e < av_len(events); e++) {
    const AvJson *event = av_at(events, e);
    const int agent = (int)av_get_int(event, "agent");
    const int file = (int)av_get_int(event, "file");
    if (agent < 0 || agent >= agent_count || file < 0 || file >= file_count) av_fail("event %d is out of range", e);
    if (rows[agent * file_count + file] < 0) {
      rows[agent * file_count + file] = labels.len;
      av_push(&labels, av_format("%s: %s", agents[agent], names[file]));
    }
  }
  const char **times = AV_NEW(const char *, until + 1);
  for (int time = 0; time <= until; time++) times[time] = av_format("%d", time);
  static const char *const columns[] = {"owner", "expires", "fencing", "content"};
  AvGrid *files = av_table(t, "files", names, file_count, columns, 4);
  static const char *const no_rows[1] = {NULL};
  AvGrid *timeline = av_table(t, "timeline", labels.len > 0 ? labels.items : no_rows, labels.len, times, until + 1);
  for (int file = 0; file < file_count; file++) {
    av_grid_set_text(files, file, OWNER, "-");
    av_grid_set(files, file, FENCING, 0);
    av_grid_set(files, file, CONTENT, content[file]);
  }
  Leases leases = {.files = files,
                   .timeline = timeline,
                   .t = t,
                   .agents = agents,
                   .names = names,
                   .file_count = file_count,
                   .rows = rows,
                   .ttl = (int)av_get_int(input, "ttl"),
                   .fencing = av_get_bool(input, "fencing"),
                   .owner = AV_NEW(int, file_count),
                   .expires = AV_NEW(int, file_count),
                   .grants = AV_NEW(int, file_count),
                   .content = AV_NEW(int, file_count),
                   .waiting = AV_NEW(AvInts, file_count),
                   .believes = AV_NEW(bool, agent_count * file_count),
                   .token = AV_NEW(int, agent_count * file_count),
                   .copy = AV_NEW(int, agent_count * file_count)};
  for (int file = 0; file < file_count; file++) {
    leases.owner[file] = -1;
    leases.content[file] = content[file];
  }
  for (int e = 0; e < av_len(events); e++) {
    const AvJson *event = av_at(events, e);
    const int now = (int)av_get_int(event, "time");
    expire(&leases, now);
    av_set(t, "time", av_int(now));
    const int agent = (int)av_get_int(event, "agent");
    const int file = (int)av_get_int(event, "file");
    const char *action = av_get_str(event, "action");
    if (strcmp(action, "claim") == 0) {
      claim(&leases, agent, file, now);
    } else if (strcmp(action, "renew") == 0) {
      renew(&leases, agent, file, now);
    } else if (strcmp(action, "write") == 0) {
      write_file(&leases, agent, file, now, (int)av_get_int(event, "add"));
    } else {
      release(&leases, agent, file, now);
    }
  }
  expire(&leases, until);
  av_set(t, "time", av_int(until));
  if (leases.lost_updates > 0) {
    av_notef(t, "Without a fencing check %d %s lost: an expired lease stopped nobody from writing", leases.lost_updates,
             leases.lost_updates == 1 ? "update was" : "updates were");
  } else {
    av_note(t, "No update was lost: every write that was taken built on the newest version of its file");
  }
}

ALGOVIZ_TOPIC("agents/file-leases", run);
