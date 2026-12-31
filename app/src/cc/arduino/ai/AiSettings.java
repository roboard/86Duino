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
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;

import processing.app.PreferencesData;

/**
 * AI assistant settings kept in the IDE preferences.txt. The API key is NOT
 * stored here: it lives only in the Hermes data folder (HERMES_HOME\.env).
 * The assistant is used as soon as the user opens it (Tools &gt; AI Assistant)
 * and an API key is saved; there is no separate on/off setting.
 */
public class AiSettings {

  public static final String PREF_PROVIDER = "ai.provider";
  public static final String PREF_MODEL = "ai.model";
  public static final String PREF_BASE_URL = "ai.base_url";
  public static final String PREF_SKILL_DIRS = "ai.skill_dirs";
  /** false when the user removed the IDE's own skill folder (&lt;IDE&gt;/hermes/skills). */
  public static final String PREF_BUILTIN_SKILLS = "ai.skill_dirs.builtin";
  public static final String PREF_CONFIRM_EDITS = "ai.confirm_edits";
  public static final String PREF_ALLOW_TERMINAL = "ai.allow_terminal";
  /** New Chat keeps the old conversation (chat_backup_*.json), to be opened again from the history menu. */
  public static final String PREF_KEEP_HISTORY = "ai.chat_history";
  public static final String PREF_PANEL_VISIBLE = "ai.panel.visible";
  public static final String PREF_PANEL_WIDTH = "ai.panel.width";
  /** Height of the message box area (below the conversation), in pixels. */
  public static final String PREF_INPUT_HEIGHT = "ai.panel.input.height";
  /** Font size of the conversation and the message box (Ctrl + mouse wheel, Ctrl and + or -); unset means the default. */
  public static final String PREF_FONT_SIZE = "ai.panel.font.size";
  /** The AI data folder (HERMES_HOME); empty means the default folder. */
  public static final String PREF_HOME_PATH = "ai.hermes.home";
  // Hidden override (not shown in the Preferences page), mostly for development.
  public static final String PREF_BUNDLE_PATH = "ai.hermes.path";

  /** Separator used to store several skill folders in one preference value. */
  private static final String DIR_SEPARATOR = File.pathSeparator;

  /** The Base URL filled in when Custom is chosen and none was set: a local llama.cpp server. */
  public static final String DEFAULT_CUSTOM_BASE_URL = "http://127.0.0.1:8080/v1";

/**
   * A model provider supported by the Preferences page. There is no built-in
   * model list: models are listed only after Test Connection succeeded, so the
   * user never picks a model the key cannot use.
   */
  public static class Provider {
    public final String id;
    public final String label;
    public final String apiKeyEnv;
    public final boolean needsBaseUrl;

    Provider(String id, String label, String apiKeyEnv, boolean needsBaseUrl) {
      this.id = id;
      this.label = label;
      this.apiKeyEnv = apiKeyEnv;
      this.needsBaseUrl = needsBaseUrl;
    }

    /**
     * The user's own server (Custom) may need no API key: a local llama.cpp
     * server does not. The public providers always need one.
     */
    public boolean keyOptional() {
      return needsBaseUrl;
    }

    @Override
    public String toString() {
      return label;
    }
  }

  /** The Custom server's API key. Versions before 2026-11 kept it as OPENAI_API_KEY. */
  public static final String CUSTOM_KEY_ENV = "CUSTOM_API_KEY";

  public static final List<Provider> PROVIDERS =Collections.unmodifiableList(Arrays.asList(
    new Provider("openai-api", "OpenAI", "OPENAI_API_KEY", false),
    new Provider("anthropic", "Anthropic (Claude)", "ANTHROPIC_API_KEY", false),
    new Provider("gemini", "Google Gemini", "GOOGLE_API_KEY", false),
    new Provider("openrouter", "OpenRouter", "OPENROUTER_API_KEY", false),
    new Provider("deepseek", "DeepSeek", "DEEPSEEK_API_KEY", false),
    // its own key (Hermes' usual name for it): an OpenAI key is never sent to another server
    new Provider("custom", "Custom (OpenAI compatible)", CUSTOM_KEY_ENV, true)
  ));

  /** Every environment variable that can hold an API key (only one is kept). */
  public static List<String> allApiKeyEnvs() {
    Set<String> names = new LinkedHashSet<>();
    for (Provider p : PROVIDERS) {
      names.add(p.apiKeyEnv);
    }
    return new ArrayList<>(names);
  }

  public static Provider findProvider(String id) {
    for (Provider p : PROVIDERS) {
      if (p.id.equals(id)) {
        return p;
      }
    }
    return PROVIDERS.get(0);
  }

  public String provider;
  public String model;
  public String baseUrl;
  /** Skill folders the user added; the IDE's own folder is {@link #builtinSkills}. */
  public List<String> skillDirs = new ArrayList<>();
  /**
   * Use the skill folder shipped with the IDE. It is not stored as a path, so
   * it still works after the IDE folder is moved or a new version installed.
   */
  public boolean builtinSkills = true;
  public boolean confirmEdits;
  public boolean allowTerminal;
  /** New Chat keeps the old conversation (see {@link #PREF_KEEP_HISTORY}). */
  public boolean keepHistory = true;
  /** Empty means the default AI data folder. */
  public String homePath = "";

  public static AiSettings load() {
    AiSettings s = new AiSettings();
    s.provider = findProvider(PreferencesData.get(PREF_PROVIDER, PROVIDERS.get(0).id)).id;
    s.model = PreferencesData.get(PREF_MODEL, "");
    s.baseUrl = PreferencesData.get(PREF_BASE_URL, "");
    s.skillDirs = splitDirs(PreferencesData.get(PREF_SKILL_DIRS, ""));
    s.builtinSkills = PreferencesData.getBoolean(PREF_BUILTIN_SKILLS, true);
    // added by hand before it became the default: keep it as the built-in entry
    File builtin = builtinSkillsDir();
    if (s.skillDirs.removeIf(d -> samePath(d, builtin))) {
      s.builtinSkills = true;
    }
    s.confirmEdits = PreferencesData.getBoolean(PREF_CONFIRM_EDITS, false);
    s.allowTerminal = PreferencesData.getBoolean(PREF_ALLOW_TERMINAL, true);
    s.keepHistory = PreferencesData.getBoolean(PREF_KEEP_HISTORY, true);
    s.homePath = PreferencesData.get(PREF_HOME_PATH, "");
    return s;
  }

  public void save() {
    PreferencesData.set(PREF_PROVIDER, provider);
    PreferencesData.set(PREF_MODEL, model == null ? "" : model);
    PreferencesData.set(PREF_BASE_URL, baseUrl == null ? "" : baseUrl);
    PreferencesData.set(PREF_SKILL_DIRS, String.join(DIR_SEPARATOR, skillDirs));
    PreferencesData.setBoolean(PREF_BUILTIN_SKILLS, builtinSkills);
    PreferencesData.setBoolean(PREF_CONFIRM_EDITS, confirmEdits);
    PreferencesData.setBoolean(PREF_ALLOW_TERMINAL, allowTerminal);
    PreferencesData.setBoolean(PREF_KEEP_HISTORY, keepHistory);
    PreferencesData.set(PREF_HOME_PATH, homePath == null ? "" : homePath);
  }

  public Provider getProvider() {
    return findProvider(provider);
  }

  /** Settings written to Hermes' configuration when changed. */
  public String runtimeSignature() {
    return processSignature() + "|" + model;
  }

  /**
   * Settings that require restarting a running Hermes process when changed.
   * Not the model: a running conversation switches models (session/set_model).
   */
  public String processSignature() {
    return provider + "|" + baseUrl + "|" + String.join(DIR_SEPARATOR, allSkillDirs()) + "|"
           + allowTerminal + "|" + homePath;
  }

  /** The IDE's own skill folder: &lt;IDE&gt;/hermes/skills (it may not exist). */
  public static File builtinSkillsDir() {
    return new File(HermesBundle.getDefault().getBundleDir(), "skills");
  }

  /**
   * The skill folders Hermes uses: the IDE's own folder (if kept and present),
   * then the user's. The order gives no precedence: Hermes refuses a skill name
   * found in two of them (see SkillFolderCheck).
   */
  public List<String> allSkillDirs() {
    List<String> dirs = new ArrayList<>();
    File builtin = builtinSkillsDir();
    if (builtinSkills && builtin.isDirectory()) {
      dirs.add(builtin.getAbsolutePath());
    }
    for (String d : skillDirs) {
      if (!samePath(d, builtin)) {
        dirs.add(d);
      }
    }
    return dirs;
  }

  static boolean samePath(String path, File file) {
    try {
      return new File(path).getAbsoluteFile().toPath().normalize().equals(file.getAbsoluteFile().toPath().normalize());
    } catch (java.nio.file.InvalidPathException e) {
      return false;
    }
  }

  private static List<String> splitDirs(String value) {
    List<String> dirs = new ArrayList<>();
    for (String d : value.split(java.util.regex.Pattern.quote(DIR_SEPARATOR))) {
      if (!d.trim().isEmpty()) {
        dirs.add(d.trim());
      }
    }
    return dirs;
  }
}
