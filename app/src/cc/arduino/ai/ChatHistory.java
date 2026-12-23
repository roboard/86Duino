/*
 * This file is part of 86Duino IDE.
 *
 * 86Duino IDE is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

package cc.arduino.ai;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.fasterxml.jackson.databind.node.ArrayNode;
import com.fasterxml.jackson.databind.node.ObjectNode;

import processing.app.Sketch;

/**
 * The AI conversation of one sketch, kept in data\.ai\chat.json inside the
 * sketch folder ("Save As" copies the data folder, so the conversation goes
 * along). It holds what the panel showed, for display, and the Hermes session
 * id, so the AI can continue the conversation with its memory.
 */
final class ChatHistory {

  /** Messages kept (yours and the AI's); tool, info and error lines do not count. */
  static final int MAX_MESSAGES = 200;

  static final String USER = "user";
  static final String AI = "ai";
  static final String TOOL = "tool";
  static final String INFO = "info";
  static final String ERROR = "error";
  /** The line under your message about what was sent with it (e.g. compile errors). */
  static final String ATTACH = "attach";

  static final class Entry {
    final String type;
    String text;
    /**
     * "2026-12-12 14:08:53": when your message was sent, or when the AI's
     * answer ended (on the last text or tool line of the answer). Null for the
     * other entries and for conversations saved before times were kept.
     */
    String time;

    Entry(String type, String text, String time) {
      this.type = type;
      this.text = text;
      this.time = time;
    }

    boolean isMessage() {
      return USER.equals(type) || AI.equals(type);
    }
  }

  final List<Entry> entries = new ArrayList<>();
  /** The Hermes session to continue, or null. */
  String sessionId;
  /** Provider, Base URL and AI workspace the session was made with (see {@link #aiSignature}). */
  String aiSignature = "";
  String sketchFolder = "";
  String board = "";
  /** Last save, in milliseconds. */
  long updated;
  /** Older messages dropped to stay within {@link #MAX_MESSAGES}. */
  int omitted;

  static File fileFor(Sketch sketch) {
    return new File(new File(sketch.getDataFolder(), ".ai"), "chat.json");
  }

  /**
   * What a Hermes session depends on: a session made with other settings is
   * not continued. Not the model: a continued session switches to today's.
   */
  static String aiSignature(AiSettings s) {
    String baseUrl = s.getProvider().needsBaseUrl && s.baseUrl != null ? s.baseUrl.trim() : "";
    return s.getProvider().id + "|" + baseUrl + "|" + HermesBundle.getDefault().getHomeDir().getAbsolutePath();
  }

  /** The saved session can be continued with these settings. */
  boolean sameAi(AiSettings s) {
    String saved = aiSignature;
    String[] parts = saved.split("\\|", -1);
    if (parts.length == 4) {
      // saved before the model was left out: provider|model|baseUrl|home
      saved = parts[0] + "|" + parts[2] + "|" + parts[3];
    }
    return saved.equals(aiSignature(s));
  }

  void clear() {
    entries.clear();
    sessionId = null;
    aiSignature = "";
    omitted = 0;
  }

  /** The AI's answer to the last message ended at this time (nothing when it has none, or its time already). */
  boolean answerEnded(String time) {
    for (int i = entries.size() - 1; i >= 0; i--) {
      Entry e = entries.get(i);
      if (USER.equals(e.type)) {
        return false;
      }
      if (AI.equals(e.type) || TOOL.equals(e.type)) {
        if (e.time != null) {
          return false;
        }
        e.time = time;
        return true;
      }
    }
    return false;
  }

  /** Drops the oldest messages beyond {@link #MAX_MESSAGES}; true when something was dropped. */
  boolean trim() {
    int messages = 0;
    for (Entry e : entries) {
      if (e.isMessage()) {
        messages++;
      }
    }
    boolean dropped = false;
    while (messages > MAX_MESSAGES && !entries.isEmpty()) {
      if (entries.remove(0).isMessage()) {
        messages--;
        omitted++;
      }
      dropped = true;
    }
    // start with a message, not with tool lines of a message that is gone
    while (dropped && !entries.isEmpty() && !entries.get(0).isMessage()) {
      entries.remove(0);
    }
    return dropped;
  }

  /** Reads a saved conversation; null when there is none or it cannot be read. */
  static ChatHistory load(File file) {
    if (!file.isFile()) {
      return null;
    }
    try {
      JsonNode root = new ObjectMapper().readTree(file);
      ChatHistory h = new ChatHistory();
      h.sessionId = root.hasNonNull("sessionId") ? root.get("sessionId").asText() : null;
      h.aiSignature = root.path("ai").asText("");
      h.sketchFolder = root.path("sketchFolder").asText("");
      h.board = root.path("board").asText("");
      h.updated = root.path("updated").asLong(0);
      h.omitted = root.path("omitted").asInt(0);
      for (JsonNode m : root.path("messages")) {
        String type = m.path("type").asText("");
        if (!type.isEmpty()) {
          h.entries.add(new Entry(type, m.path("text").asText(""), m.hasNonNull("time") ? m.get("time").asText() : null));
        }
      }
      return h;
    } catch (IOException | RuntimeException e) {
      System.err.println("Could not read the AI conversation " + file + ": " + e);
      return null;
    }
  }

  /** Writes the conversation (through a temporary file, so a crash never leaves half a file). */
  void save(File file) throws IOException {
    ObjectMapper mapper = new ObjectMapper();
    ObjectNode root = mapper.createObjectNode();
    root.put("version", 1);
    root.put("updated", updated);
    if (sessionId != null) {
      root.put("sessionId", sessionId);
    }
    root.put("ai", aiSignature);
    root.put("sketchFolder", sketchFolder);
    root.put("board", board);
    root.put("omitted", omitted);
    ArrayNode messages = root.putArray("messages");
    for (Entry e : entries) {
      ObjectNode m = messages.addObject().put("type", e.type).put("text", e.text);
      if (e.time != null) {
        m.put("time", e.time);
      }
    }
    File dir = file.getParentFile();
    Files.createDirectories(dir.toPath());
    File tmp = new File(dir, file.getName() + ".tmp");
    mapper.writerWithDefaultPrettyPrinter().writeValue(tmp, root);
    Files.move(tmp.toPath(), file.toPath(), StandardCopyOption.REPLACE_EXISTING);
  }

  /**
   * Keeps the conversation as chat_backup_yyyyMMddHHmmss.json next to it
   * (New Chat with the conversation history on): the history menu beside New
   * Chat opens it again. Returns the kept file, or null.
   */
  static File backup(File file) {
    if (!file.isFile()) {
      return null;
    }
    File dir = file.getParentFile();
    String stamp = new java.text.SimpleDateFormat("yyyyMMddHHmmss").format(new java.util.Date());
    File to = new File(dir, "chat_backup_" + stamp + ".json");
    for (int n = 2; to.exists(); n++) {
      to = new File(dir, "chat_backup_" + stamp + "_" + n + ".json");
    }
    try {
      Files.move(file.toPath(), to.toPath());
      return to;
    } catch (IOException e) {
      System.err.println("Could not back up the AI conversation " + file + ": " + e);
      return null;
    }
  }

  private static final java.util.regex.Pattern BACKUP_NAME =
      java.util.regex.Pattern.compile("chat_backup_(\\d{14})(?:_(\\d+))?\\.json");

  /** The kept conversations in this folder (data\.ai), the newest first. */
  static List<File> backups(File dir) {
    List<File> found = new ArrayList<>();
    File[] files = dir == null ? null : dir.listFiles();
    if (files == null) {
      return found;
    }
    for (File f : files) {
      if (f.isFile() && BACKUP_NAME.matcher(f.getName()).matches()) {
        found.add(f);
      }
    }
    // by the time in the name, then by the number after it (_2, _3 ...)
    found.sort((a, b) -> {
      java.util.regex.Matcher ma = BACKUP_NAME.matcher(a.getName());
      java.util.regex.Matcher mb = BACKUP_NAME.matcher(b.getName());
      ma.matches();
      mb.matches();
      int c = mb.group(1).compareTo(ma.group(1));
      if (c != 0) {
        return c;
      }
      int na = ma.group(2) == null ? 1 : Integer.parseInt(ma.group(2));
      int nb = mb.group(2) == null ? 1 : Integer.parseInt(mb.group(2));
      return Integer.compare(nb, na);
    });
    return found;
  }

  /** When a kept conversation was put away, from its name ("2026-11-18 13:30"), or null. */
  static String backupTime(String name) {
    java.util.regex.Matcher m = BACKUP_NAME.matcher(name);
    if (!m.matches()) {
      return null;
    }
    try {
      java.util.Date d = new java.text.SimpleDateFormat("yyyyMMddHHmmss").parse(m.group(1));
      return new java.text.SimpleDateFormat("yyyy-MM-dd HH:mm").format(d);
    } catch (java.text.ParseException e) {
      return null;
    }
  }

  /** The first question of the conversation on one line, or "". */
  String firstQuestion() {
    for (Entry e : entries) {
      if (USER.equals(e.type)) {
        return e.text.replaceAll("\\s+", " ").trim();
      }
    }
    return "";
  }

  /** Removes the saved conversation, and the .ai and data folders when nothing else is in them. */
  static void delete(File file) {
    if (file.isFile() && !file.delete()) {
      return;
    }
    File ai = file.getParentFile();
    File[] left = ai.listFiles();
    if (left != null && left.length == 0 && ai.delete()) {
      File data = ai.getParentFile();
      left = data.listFiles();
      if (left != null && left.length == 0) {
        data.delete();
      }
    }
  }
}
