/*
 * This file is part of 86Duino IDE.
 *
 * 86Duino IDE is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

package cc.arduino.ai;

import static processing.app.I18n.tr;

import java.awt.BorderLayout;
import java.awt.CardLayout;
import java.awt.Color;
import java.awt.Component;
import java.awt.Dimension;
import java.awt.FlowLayout;
import java.awt.Font;
import java.awt.Graphics;
import java.awt.event.HierarchyEvent;
import java.awt.event.KeyAdapter;
import java.awt.event.KeyEvent;
import java.io.File;
import java.io.IOException;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CompletionException;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicReference;

import javax.swing.BorderFactory;
import javax.swing.Box;
import javax.swing.BoxLayout;
import javax.swing.DefaultComboBoxModel;
import javax.swing.JButton;
import javax.swing.JComboBox;
import javax.swing.JComponent;
import javax.swing.JLabel;
import javax.swing.JOptionPane;
import javax.swing.JPanel;
import javax.swing.JScrollPane;
import javax.swing.JSplitPane;
import javax.swing.JTextArea;
import javax.swing.JTextPane;
import javax.swing.SwingConstants;
import javax.swing.SwingUtilities;
import javax.swing.Timer;

import com.fasterxml.jackson.databind.JsonNode;

import processing.app.Base;
import processing.app.BaseNoGui;
import processing.app.Editor;
import processing.app.EditorTab;
import processing.app.I18n;
import processing.app.PreferencesData;
import processing.app.Sketch;
import processing.app.SketchController;
import processing.app.SketchFile;
import processing.app.Theme;
import processing.app.helpers.Keys;

/**
 * The AI assistant side panel of one editor window. It owns one "hermes acp"
 * process whose working directory is the sketch folder, shows the
 * conversation, asks the user before the AI changes files or runs commands,
 * and reloads the sketch after the AI changed it.
 */
public class AiChatPanel extends JPanel implements AcpClient.Listener {

  private static final String CARD_CHAT = "chat";
  private static final String CARD_SETUP = "setup";

  private final Editor editor;
  private final Base base;

  /** The look and feel's font of the conversation: the default size. */
  /** The conversation's font: ai.font of the theme, or the look and feel's text font. */
  private final Font defaultFont = AiTheme.chatFont(new JTextPane().getFont());
  private final ChatView chatView = new ChatView(defaultFont);
  private final JTextArea input = new JTextArea(3, 20) {
    @Override
    protected void paintComponent(Graphics g) {
      super.paintComponent(g);
      if (getDocument().getLength() == 0) {
        // the hint, until something is typed
        java.awt.Insets in = getInsets();
        g.setColor(AiTheme.mix(getBackground(), getForeground(), 0.5));
        g.setFont(getFont());
        g.drawString(tr("Ask a question..."), in.left, in.top + g.getFontMetrics().getAscent());
      }
    }
  };
  /** "Send", and "Stop" while the AI answers. */
  private final JButton sendButton = AiWidgets.button(tr("Send"), AiTheme.sendBg(), AiTheme.sendFg(),
                                                      AiTheme.mix(AiTheme.sendBg(), AiTheme.sendFg(), 0.3));
  /** The ▶ and ■ of Send and Stop, as tall as the button's text (made with the button). */
  private AiWidgets.ShapeIcon playIcon;
  private AiWidgets.ShapeIcon stopIcon;
  private final JButton newButton = AiWidgets.button(tr("New Chat"), AiTheme.chatBg(), AiTheme.chatFg(),
                                                     AiTheme.mix(AiTheme.chatBg(), AiTheme.chatFg(), 0.25));
  /** The \u25bc right beside New Chat: the conversations New Chat kept (only with the conversation history on). */
  private final JButton historyButton = AiWidgets.button("", AiTheme.chatBg(), AiTheme.chatFg(),
                                                         AiTheme.mix(AiTheme.chatBg(), AiTheme.chatFg(), 0.25));
  /** Under the title bar: what the AI is doing ("Thinking...", "Reading xxx"). */
  private final StatusLine statusLabel = new StatusLine();
  /** The title bar with the model's logo and the model box, and the status line. */
  private AiHeader header;
  /** Puts the error output of the console (e.g. compiler errors) into the message box. */
  private final JButton attachButton = AiWidgets.button(tr("Attach the compile error messages"), AiTheme.attachBg(),
                                                        AiTheme.attachFg(),
                                                        AiTheme.mix(AiTheme.attachBg(), AiTheme.attachFg(), 0.3));
  /** Compile errors put into the message box: at most this many lines and characters (the first part is kept). */
  private static final int MAX_ERROR_LINES = 100;
  private static final int MAX_ERROR_CHARS = 10000;
  /** "There are no compile error messages..." in the conversation, replaced by the next one. */
  private Component errorsNotice;
  /**
   * The model in use, in the title bar after "AI Assistant". As wide as the
   * longest model name in the list, up to a limit (the list that drops down
   * shows every name whole); with too little room before New Chat the title
   * bar's layout makes it narrower and the name is cut ("..."). Empty when the model list
   * could not be fetched.
   */
  private final JComboBox<String> modelCombo = new JComboBox<String>() {
    @Override
    public Dimension getPreferredSize() {
      Dimension d = super.getPreferredSize(); // the look and feel's: the widest name
      // as tall as Send; the arrow is a square as tall as the box, so a taller
      // box needs that much more width too
      int height = sendButton.getPreferredSize().height;
      d.width += Math.max(0, height - d.height);
      d.width = Math.max(Theme.scale(MODEL_MIN_WIDTH), Math.min(Theme.scale(MODEL_MAX_WIDTH), d.width));
      d.height = height;
      return d;
    }

    @Override
    public Dimension getMaximumSize() {
      return getPreferredSize();
    }
  };
  /** Even a very short name gets a box this wide, so it is easy to click. */
  private static final int MODEL_MIN_WIDTH = 50;
  /** All models of a provider are listed: one very long name does not fill the title bar. */
  private static final int MODEL_MAX_WIDTH = 220;
  /** True while the panel fills the model box (not a choice of the user). */
  private boolean fillingModels;
  /** The model list the model box shows, see {@link #modelLists}. */
  private CompletableFuture<List<String>> shownModels;
  /**
   * "Could not find any models on the network." (with Retry), or for a local
   * AI server "could not connect, looked for every 3 seconds", in the
   * conversation; taken away when the list is fetched again.
   */
  private Component modelNotice;
  /**
   * Counts the background looks for a local AI server that did not answer
   * (every 3 seconds): a look of an older count stops. Changed on the event
   * thread only.
   */
  private volatile int serverProbe;
  /** Send waits for the local AI server's quick check. */
  private boolean checkingServer;
  /** The local AI server answered the check just now: send without checking again. */
  private boolean serverChecked;
  /** "Retry", shown when the model list could not be fetched. */
  private final JButton retryButton = new JButton(tr("Retry"));
  private final JButton openPrefsButton = new JButton(tr("Open AI Settings..."));
  /** Counts the checks for the local AI server, so the answer of an older one (the panel closed since) is ignored. */
  private int localServerCheck;
  /** This panel set up the local AI server: says so once the chat is shown. */
  private boolean localServerNotice;
  /** A text area, not an HTML label: HTML labels do not wrap Chinese text. */
  private final JTextArea setupText = new JTextArea();
  private final JPanel cards = new JPanel(new CardLayout());

  // Font size of the conversation and the message box (Ctrl + mouse wheel, Ctrl and + or -),
  // shared by all windows. The model box and the buttons keep theirs.
  private static final int FONT_MIN = 8;
  private static final int FONT_MAX = 40;
  /** Open AI panels, so a font size change reaches every window. */
  private static final java.util.Set<AiChatPanel> PANELS =
      java.util.Collections.newSetFromMap(new java.util.WeakHashMap<>());
  /** Wheel turns not used yet: a touchpad sends many small ones. */
  private double pendingWheel;

  // The conversation above, the message box below, the border between them can be dragged.
  private JSplitPane chat;
  private JScrollPane transcriptScroll;
  private JPanel inputPanel;
  /** The message box's smallest height (three lines and the row below); it follows the font. */
  private int inputMin;
  /**
   * The message box height the user chose by dragging the divider (this time
   * or last time). Every layout shows it again, cut to what fits: a smaller
   * window does not change it, so the box gets its height back.
   */
  private int savedInput;

  // Conversation state. Changed on the event thread only, except where noted.
  private AcpClient client;
  private String sessionId;
  private File sessionFolder;
  private String sessionSettings;
  private String sessionBoard;
  /** The model the session uses (it may differ from the one chosen since), or null. */
  private String sessionModel;
  private boolean contextSent;
  private volatile boolean busy;
  /** Stop was pressed during this turn: the turn thread stops at the next step. */
  private volatile boolean stopRequested;
  /** Set by the turn thread once the message is sent, for Stop. */
  private volatile AcpClient turnClient;
  private volatile String turnSession;
  private boolean lastWasAssistantText;
  /** Settings the current session was made (or continued) with, see {@link ChatHistory#aiSignature}. */
  private String sessionAi;

  // The conversation saved in the sketch (data\.ai\chat.json).
  private ChatHistory history = new ChatHistory();
  private boolean historyLoaded;
  /** Something was shown since the last save. */
  private boolean historyDirty;
  /** False while a saved conversation is drawn again, so it is not recorded twice. */
  private boolean recording = true;
  /** A saved session to continue with the next message, or null. */
  private String resumeSessionId;
  /** Set (by the turn thread) while Hermes replays a continued session: that replay is not shown. */
  private volatile boolean replaying;

  /** "Thinking..." and "Answering..." without anything new for this long: waiting for the model again. */
  private static final int QUIET_MS = 5000;
  /** What the model does in this turn (no tool running), for the status line, and since when. */
  private String phase = "";
  private long phaseSince;
  /** The tools running now, by toolCallId: the status line shows the newest one. */
  private final Map<String, RunningTool> runningTools = new LinkedHashMap<>();
  /** The permission dialog is open: the status line says so whatever arrives meanwhile. */
  private boolean askingPermission;
  /** Hermes does not tell when the model writes a tool call (a whole file, say): only silence shows it. */
  private final Timer quietTimer = new Timer(QUIET_MS, e -> modelDoes(tr("Waiting for the model...")));

  private static final class RunningTool {
    final String line;
    final long since = System.nanoTime();

    RunningTool(String line) {
      this.line = line;
    }
  }
  /**
   * The kept conversation shown (the name of a chat_backup_*.json in
   * data\.ai), or null: the current conversation (chat.json). Kept as a name,
   * so it follows the sketch through Save As (the data folder is copied).
   */
  private String shownBackup;
  /** The chat is shown, not the setup hint: New Chat and the \u25bc can be used. */
  private boolean chatReady;
  /** The history menu shows this many conversations at most; more scroll. */
  private static final int HISTORY_ROWS = 10;
  /** The first New Chat that kept a conversation said where it went (once, for all windows). */
  private static final String PREF_HISTORY_HINT = "ai.chat_history.hint_shown";
  /** The history menu's text of each kept conversation, by its path and time of change. */
  private static final Map<String, String> backupLabels = new ConcurrentHashMap<>();

  /** Edit tool calls of the current turn: toolCallId to the files it touches. */
  private final Map<String, List<File>> editToolCalls = new ConcurrentHashMap<>();
  /** Every tool call of the current turn, so failures can be reported. */
  private final Map<String, String> toolCallTitles = new ConcurrentHashMap<>();

  public AiChatPanel(Editor editor, Base base) {
    super(new BorderLayout());
    this.editor = editor;
    this.base = base;
    setMinimumSize(Theme.scale(new Dimension(260, 200)));
    setPreferredSize(Theme.scale(new Dimension(380, 400)));

    // Title bar in the toolbar's color, as tall as the toolbar beside it: the
    // model's logo, the title, the model box, New Chat and the X; under it the
    // status line, as tall as the editor's row of tabs
    Color headerFg = AiTheme.headerFg();
    JLabel title = new JLabel(tr("AI Assistant"));
    Font titleFont = AiTheme.inPanelFont(title.getFont());
    title.setFont(titleFont.deriveFont(Font.BOLD, titleFont.getSize2D() + 3));
    title.setForeground(headerFg);
    // New Chat and the X as big as the title
    newButton.setFont(title.getFont().deriveFont(Font.PLAIN));
    // little room around the text, so the buttons are not much bigger than it
    newButton.setBorder(BorderFactory.createEmptyBorder(Theme.scale(2), Theme.scale(6), Theme.scale(2), Theme.scale(6)));
    JPanel headerButtons = new JPanel();
    headerButtons.setLayout(new BoxLayout(headerButtons, BoxLayout.X_AXIS));
    headerButtons.setOpaque(false);
    newButton.setToolTipText(tr("Start a new conversation"));
    newButton.addActionListener(e -> newConversation());
    headerButtons.add(newButton);
    // the \u25bc touches New Chat: the two look like one button
    historyButton.setToolTipText(tr("Conversation history"));
    historyButton.addActionListener(e -> showHistoryMenu());
    headerButtons.add(historyButton);
    headerButtons.add(Box.createHorizontalStrut(Theme.scale(6)));
    JButton hide = AiWidgets.button("", AiTheme.chatBg(), AiTheme.chatFg(),
                                    AiTheme.mix(AiTheme.chatBg(), AiTheme.chatFg(), 0.25));
    hide.setToolTipText(tr("Hide the AI Assistant"));
    hide.addActionListener(e -> editor.setAiPanelVisible(false));
    // a square as tall as New Chat, with an X about as big as a capital letter
    // of the title in its middle: no border, and as much room left as right
    int side = newButton.getPreferredSize().height;
    int cross = Math.round(title.getFont().getSize2D() * 0.6f);
    if ((side - cross) % 2 != 0) {
      cross++;
    }
    hide.setIcon(new AiWidgets.ShapeIcon(AiWidgets.Shape.CLOSE, cross));
    hide.setBorder(BorderFactory.createEmptyBorder());
    hide.setPreferredSize(new Dimension(side, side));
    hide.setMinimumSize(hide.getPreferredSize());
    hide.setMaximumSize(hide.getPreferredSize());
    newButton.setMaximumSize(newButton.getPreferredSize());
    // the \u25bc as tall as New Chat, a little narrower than tall
    historyButton.setIcon(new AiWidgets.ShapeIcon(AiWidgets.Shape.DOWN, cross));
    historyButton.setBorder(BorderFactory.createEmptyBorder());
    Dimension arrowSize = new Dimension(Math.max(cross + Theme.scale(8), side * 4 / 5), side);
    historyButton.setPreferredSize(arrowSize);
    historyButton.setMinimumSize(arrowSize);
    historyButton.setMaximumSize(arrowSize);
    historyButton.setVisible(false);
    headerButtons.add(hide);
    header = new AiHeader(editor, title, modelCombo, headerButtons, statusLabel);
    add(header, BorderLayout.NORTH);

    // Chat card
    transcriptScroll = new JScrollPane(chatView, JScrollPane.VERTICAL_SCROLLBAR_AS_NEEDED,
                                       JScrollPane.HORIZONTAL_SCROLLBAR_NEVER);
    transcriptScroll.setBorder(null);
    transcriptScroll.getViewport().setBackground(AiTheme.chatBg());
    chatView.addMouseWheelListener(this::mouseWheel);
    chatView.setCodeActions(new ChatView.CodeActions() {
      @Override
      public void diff(String code, JComponent button) {
        diffCode(code, button);
      }

      @Override
      public void apply(String code, JComponent button) {
        applyCode(code, button);
      }

      @Override
      public void prepare(org.fife.ui.rsyntaxtextarea.RSyntaxTextArea area, boolean arduino) {
        prepareCodeArea(area, arduino);
      }
    });

    Color inputBg = AiTheme.inputBg();
    Color inputFg = AiTheme.inputFg();
    input.setBackground(inputBg);
    input.setForeground(inputFg);
    input.setCaretColor(inputFg);
    input.setSelectionColor(AiTheme.mix(inputBg, AiTheme.sendBg(), 0.7));
    input.setSelectedTextColor(AiTheme.readableOn(input.getSelectionColor()));
    input.setBorder(BorderFactory.createEmptyBorder(Theme.scale(6), Theme.scale(8), Theme.scale(4), Theme.scale(8)));
    input.setLineWrap(true);
    // Ctrl+Z / Ctrl+Y in the box: its own last steps, never the sketch's (Send can be undone too)
    InputUndo.install(input);
    input.setWrapStyleWord(true);
    input.setToolTipText(tr("Enter: send, Shift+Enter: new line"));
    input.addKeyListener(new KeyAdapter() {
      @Override
      public void keyPressed(KeyEvent e) {
        if (e.getKeyCode() != KeyEvent.VK_ENTER) {
          return;
        }
        e.consume();
        if (e.isShiftDown() || e.isControlDown()) {
          // a text area has no binding for Shift+Enter: the line break is added here
          input.replaceSelection("\n");
        } else {
          send();
        }
      }
    });
    input.addMouseWheelListener(this::mouseWheel);
    sendButton.addActionListener(e -> {
      if (busy) {
        stop();
      } else {
        send();
      }
    });
    // Send and the model box (in the title bar) are as big as New Chat and the
    // X at the top, so all the buttons look alike.
    Font rowFont = newButton.getFont();
    // "Send ▶" and "Stop ■" take turns on the button: as wide as the wider one, so nothing moves
    sendButton.setFont(rowFont.deriveFont(Font.BOLD));
    int iconSize = textHeight(sendButton.getFont(), tr("Send"));
    playIcon = new AiWidgets.ShapeIcon(AiWidgets.Shape.PLAY, iconSize);
    stopIcon = new AiWidgets.ShapeIcon(AiWidgets.Shape.STOP, iconSize);
    sendButton.setIcon(playIcon);
    // little room around the text and the icon
    sendButton.setBorder(BorderFactory.createEmptyBorder(Theme.scale(2), Theme.scale(8), Theme.scale(2), Theme.scale(8)));
    sendButton.setHorizontalTextPosition(SwingConstants.LEADING);
    sendButton.setIconTextGap(Theme.scale(6));
    Dimension sendSize = widestSize(sendButton, tr("Send"), tr("Stop"));
    sendSize.height = newButton.getPreferredSize().height; // exactly as tall as New Chat
    sendButton.setPreferredSize(sendSize);
    sendButton.setMinimumSize(sendSize);
    sendButton.setMaximumSize(sendSize);
    AiWidgets.styleCombo(modelCombo, AiTheme.modelBg(), AiTheme.modelFg(),
                         AiTheme.mix(AiTheme.modelBg(), AiTheme.modelFg(), 0.3));
    modelCombo.setFont(rowFont);
    modelCombo.setMaximumRowCount(ModelBox.ROWS);
    modelCombo.setMinimumSize(Theme.scale(new Dimension(60, 0)));
    modelCombo.addActionListener(e -> modelChosen());
    modelCombo.setEnabled(false);
    // "Attach the compile error messages" puts the console's errors into the
    // message box, to be sent (or changed) like any message: as tall as Send
    attachButton.setToolTipText(tr("Puts the error messages of the console below the editor (stderr) into the message box"));
    attachButton.setFont(AiTheme.inPanelFont(new JLabel().getFont()));
    attachButton.setBorder(BorderFactory.createEmptyBorder(Theme.scale(2), Theme.scale(8), Theme.scale(2), Theme.scale(8)));
    attachButton.addActionListener(e -> attachCompileErrors());
    Dimension attachSize = attachButton.getPreferredSize();
    attachSize.height = sendSize.height;
    attachButton.setPreferredSize(attachSize);
    attachButton.setMaximumSize(attachSize);
    attachButton.setMinimumSize(new Dimension(Theme.scale(40), sendSize.height));

    // The message box fills the bottom, with no frame; under it, without a
    // border, the row of Attach and Send, as tall as the editor's line status
    // beside it, the buttons at its top (level with the line status's top
    // edge), away from the window's bottom edge. A long message scrolls inside
    // the box and never covers the row.
    JScrollPane inputScroll = new JScrollPane(input, JScrollPane.VERTICAL_SCROLLBAR_AS_NEEDED,
                                              JScrollPane.HORIZONTAL_SCROLLBAR_NEVER);
    inputScroll.setBorder(null);
    inputScroll.getViewport().setBackground(inputBg);
    JPanel inputRow = new JPanel() {
      @Override
      public Dimension getPreferredSize() {
        Dimension d = super.getPreferredSize();
        int lineStatus = editor == null ? 0 : editor.getLineStatusHeight();
        d.height = Math.max(d.height, lineStatus);
        return d;
      }
    };
    inputRow.setLayout(new BoxLayout(inputRow, BoxLayout.X_AXIS));
    inputRow.setOpaque(false);
    inputRow.setBorder(BorderFactory.createEmptyBorder(0, Theme.scale(6), Theme.scale(3), Theme.scale(6)));
    attachButton.setAlignmentY(Component.TOP_ALIGNMENT);
    sendButton.setAlignmentY(Component.TOP_ALIGNMENT);
    inputRow.add(attachButton);
    inputRow.add(Box.createHorizontalGlue());
    inputRow.add(Box.createHorizontalStrut(Theme.scale(8)));
    inputRow.add(sendButton);
    inputPanel = new JPanel(new BorderLayout());
    inputPanel.setBackground(inputBg);
    inputPanel.add(inputScroll, BorderLayout.CENTER);
    inputPanel.add(inputRow, BorderLayout.SOUTH);

    installFontSizeKeys();
    applyFontSize(); // the size chosen last time, before the message box is measured

    // The border between the conversation and the message box can be dragged:
    // the message box keeps at least its height with the row below, and takes at most
    // three quarters of the height.
    inputMin = inputPanel.getPreferredSize().height;
    inputPanel.setMinimumSize(new Dimension(0, inputMin));
    chat = new JSplitPane(JSplitPane.VERTICAL_SPLIT, transcriptScroll, inputPanel);
    // The divider is a plain bar in ai.input.divider.bgcolor (by default the
    // gray of the editor's split bars), drawn here like the bar between the
    // editor and the panel: the look and feel's own divider draws its gray
    // and its lines in the IDE whatever the split pane's color.
    // It still shows the resize cursor and can be dragged.
    // only the user's drag is remembered, not where layouts and resizes put the divider
    AiWidgets.styleDivider(chat, AiTheme.inputDividerBg(), () -> {
      int input = chat.getHeight() - chat.getDividerLocation() - chat.getDividerSize();
      savedInput = Math.max(inputMin, input);
      PreferencesData.setInteger(AiSettings.PREF_INPUT_HEIGHT, savedInput);
    });
    chat.setContinuousLayout(true);
    chat.setResizeWeight(1D); // a taller window gives the conversation the room
    chat.setBorder(null);
    chat.setDividerSize(Theme.scale(6));
    Keys.killBinding(chat, Keys.ctrl(KeyEvent.VK_TAB));
    Keys.killBinding(chat, Keys.ctrlShift(KeyEvent.VK_TAB));
    savedInput = PreferencesData.getInteger(AiSettings.PREF_INPUT_HEIGHT, inputMin);
    // Each new size places the divider again from the remembered height. (Until
    // the split pane is first painted, a resize does not move its divider: the
    // message box would take all the new height.)
    chat.addComponentListener(new java.awt.event.ComponentAdapter() {
      @Override
      public void componentResized(java.awt.event.ComponentEvent e) {
        placeDivider();
      }
    });
    cards.add(chat, CARD_CHAT);

    // Setup card, shown while no API key is saved
    JPanel setup = new JPanel(new BorderLayout(0, Theme.scale(10)));
    setup.setBorder(BorderFactory.createEmptyBorder(Theme.scale(20), Theme.scale(16), Theme.scale(20), Theme.scale(16)));
    setupText.setEditable(false);
    setupText.setFocusable(false);
    setupText.setOpaque(false);
    setupText.setLineWrap(true);
    setupText.setWrapStyleWord(false);
    setupText.setFont(new JLabel().getFont());
    setupText.setBorder(null);
    setup.add(setupText, BorderLayout.NORTH);
    openPrefsButton.addActionListener(e -> openSettings());
    retryButton.addActionListener(e -> {
      pickFailedFor = null; // try the model list again
      refreshSetupState();
    });
    JPanel p = new JPanel(new FlowLayout(FlowLayout.LEFT, 0, 0));
    p.add(retryButton);
    p.add(Box.createHorizontalStrut(Theme.scale(6)));
    p.add(openPrefsButton);
    setup.add(p, BorderLayout.CENTER);
    cards.add(setup, CARD_SETUP);
    add(cards, BorderLayout.CENTER);

    // the model list is fetched when the panel is opened (again, after it failed);
    // without an API key, a local AI server is looked for each time it is opened
    addHierarchyListener(e -> {
      if ((e.getChangeFlags() & HierarchyEvent.SHOWING_CHANGED) == 0) {
        return;
      }
      if (isShowing()) {
        AiSettings settings = AiSettings.load();
        HermesBundle bundle = HermesBundle.getDefault();
        if (setupProblem(settings, bundle) == null) {
          showModelList(settings, bundle, true);
          checkServerOnOpen(settings, bundle);
        } else {
          checkLocalServer();
        }
      } else {
        // closed: a check still running is ignored, and the next opening looks again
        localServerCheck++;
        // the same for the local AI server looked for every 3 seconds (its note goes with it)
        serverProbe++;
        chatView.removeNote(modelNotice);
        modelNotice = null;
      }
    });
    PANELS.add(this);
    AiPreferencesPanel.moveOldCustomKey(); // before the first check: it may still be stored the old way
    refreshSetupState();
  }

  /**
   * Shows the message box at the height the user chose, kept between its
   * smallest height and three quarters of the height (only on the screen:
   * the chosen height is kept).
   */
  private void placeDivider() {
    int height = chat.getHeight();
    if (height <= 0) {
      return;
    }
    int maxInput = Math.max(inputMin, height * 3 / 4);
    transcriptScroll.setMinimumSize(new Dimension(0, height - maxInput - chat.getDividerSize()));
    int input = Math.max(inputMin, Math.min(maxInput, savedInput));
    chat.setDividerLocation(height - input - chat.getDividerSize());
  }

  /** File &gt; Appearance &gt; Reset Settings: the message box at its smallest height again. */
  public void resetInputHeight() {
    PreferencesData.remove(AiSettings.PREF_INPUT_HEIGHT);
    savedInput = inputMin;
    placeDivider();
  }

  // ------------------------------------------------------------------ font size

  /** The conversation's font size: the one chosen with Ctrl + mouse wheel or Ctrl and + or -, or the default. */
  private int fontSize() {
    int size = PreferencesData.getInteger(AiSettings.PREF_FONT_SIZE, defaultFont.getSize());
    return Math.max(FONT_MIN, Math.min(FONT_MAX, size));
  }

  /**
   * Ctrl + mouse wheel makes the conversation and the message box bigger
   * (wheel up) or smaller, in every window; other turns scroll as usual.
   */
  private void mouseWheel(java.awt.event.MouseWheelEvent e) {
    if (!e.isControlDown()) {
      // a listener here keeps the scroll pane from getting the turn: pass it on
      java.awt.Component parent = e.getComponent().getParent();
      if (parent != null) {
        parent.dispatchEvent(e);
      }
      return;
    }
    e.consume();
    double turn = e.getPreciseWheelRotation();
    if (turn == 0) {
      return;
    }
    if (pendingWheel != 0 && Math.signum(turn) != Math.signum(pendingWheel)) {
      pendingWheel = 0; // the other direction starts afresh
    }
    pendingWheel += turn;
    // a whole notch is one point; a touchpad's small turns add up to one
    int steps = (int) pendingWheel;
    if (steps == 0) {
      return;
    }
    pendingWheel -= steps;
    changeFontSize(-steps);
  }

  /**
   * Ctrl and + (also = on the same key) or -, with the number pad's too, while
   * the keyboard is in the AI panel. Bound to the panel, so the editor's menu
   * items with these keys do not get them there and the sketch keeps its size.
   */
  private void installFontSizeKeys() {
    bindFontSize(1, Keys.ctrl(KeyEvent.VK_PLUS), Keys.ctrlShift(KeyEvent.VK_PLUS), Keys.ctrl(KeyEvent.VK_EQUALS),
                 Keys.ctrlShift(KeyEvent.VK_EQUALS), Keys.ctrl(KeyEvent.VK_ADD));
    bindFontSize(-1, Keys.ctrl(KeyEvent.VK_MINUS), Keys.ctrl(KeyEvent.VK_SUBTRACT));
    // A click beside the texts takes the keyboard from the editor, so the keys
    // work here too; in the AI panel already, it stays where it is.
    java.awt.event.MouseAdapter click = new java.awt.event.MouseAdapter() {
      @Override
      public void mousePressed(java.awt.event.MouseEvent e) {
        Component owner = java.awt.KeyboardFocusManager.getCurrentKeyboardFocusManager().getFocusOwner();
        if (owner == null || !SwingUtilities.isDescendingFrom(owner, AiChatPanel.this)) {
          input.requestFocusInWindow();
        }
      }
    };
    chatView.addMouseListener(click);
    transcriptScroll.addMouseListener(click); // below a short conversation
  }

  private void bindFontSize(int change, javax.swing.KeyStroke... keys) {
    javax.swing.Action action = new javax.swing.AbstractAction() {
      @Override
      public void actionPerformed(java.awt.event.ActionEvent e) {
        if (chatReady) { // not on the setup page, where it would not be seen
          changeFontSize(change);
        }
      }
    };
    for (javax.swing.KeyStroke key : keys) {
      Keys.bind(this, action, key, WHEN_ANCESTOR_OF_FOCUSED_COMPONENT);
    }
  }

  /** So many points bigger (or smaller, below 0), in every window. */
  private void changeFontSize(int change) {
    int size = Math.max(FONT_MIN, Math.min(FONT_MAX, fontSize() + change));
    if (size != fontSize()) {
      PreferencesData.setInteger(AiSettings.PREF_FONT_SIZE, size);
      for (AiChatPanel panel : new ArrayList<>(PANELS)) {
        panel.applyFontSize();
      }
    }
  }

  /** Shows the conversation and the message box in the chosen font size. */
  private void applyFontSize() {
    int size = fontSize();
    Font font = defaultFont.deriveFont((float) size);
    Component owner = java.awt.KeyboardFocusManager.getCurrentKeyboardFocusManager().getFocusOwner();
    boolean inChat = owner != null && SwingUtilities.isDescendingFrom(owner, chatView);
    // the conversation's labels and tool lines are one point smaller
    chatView.setFonts(font);
    if (inChat && !SwingUtilities.isDescendingFrom(owner, chatView)) {
      input.requestFocusInWindow(); // the text with the keyboard was made anew: the next key still comes here
    }
    input.setFont(font);
    if (chat == null) {
      return; // being made: the message box is measured next
    }
    // the message box keeps room for three lines in the new size
    inputMin = inputPanel.getPreferredSize().height;
    inputPanel.setMinimumSize(new Dimension(0, inputMin));
    placeDivider();
    revalidate();
  }

  /** How tall the letters of the text really are in this font (not the line height). */
  private static int textHeight(Font font, String text) {
    java.awt.font.FontRenderContext frc = new java.awt.font.FontRenderContext(null, true, true);
    double h = font.createGlyphVector(frc, text).getVisualBounds().getHeight();
    return Math.max(Theme.scale(6), (int) Math.round(h));
  }

  /** The size of the button with the longest of these texts. */
  private static Dimension widestSize(JButton button, String... texts) {
    String text = button.getText();
    Dimension size = new Dimension();
    for (String t : texts) {
      button.setText(t);
      Dimension d = button.getPreferredSize();
      size.width = Math.max(size.width, d.width);
      size.height = Math.max(size.height, d.height);
    }
    button.setText(text);
    return size;
  }

  /**
   * Draws the bar between the editor and this panel in the theme's color (a
   * pale blue) instead of the look and feel's gray. Call it right after the
   * split pane is made, before its other settings.
   */
  public static void styleDivider(JSplitPane split) {
    AiWidgets.styleDivider(split, AiTheme.dividerBg());
  }

  /** The same, and {@code dragged} runs when the user has dragged the divider with the mouse. */
  public static void styleDivider(JSplitPane split, Runnable dragged) {
    AiWidgets.styleDivider(split, AiTheme.dividerBg(), dragged);
  }

  // ------------------------------------------------------------------ setup

  /** Shows the setup hint instead of the chat when the assistant cannot run. */
  public void refreshSetupState() {
    loadHistory();
    AiSettings settings = AiSettings.load();
    HermesBundle bundle = HermesBundle.getDefault();
    String problem = setupProblem(settings, bundle);
    if (problem != null && AiPreferencesPanel.isSaving()) {
      // OK was just pressed: the key may not be on disk yet
      problem = tr("Saving the AI settings...");
    } else if (problem != null && pickModelAutomatically(settings, bundle)) {
      problem = tr("Choosing an AI model...");
    }
    boolean listFailed = problem != null && modelListFailed(settings, bundle);
    if (listFailed) {
      problem = tr("Could not get the model list. Please check the network connection.");
      if (!pickFailedError.isEmpty()) {
        problem += "<br><br>" + I18n.format(tr("Error: {0}"), pickFailedError);
      }
    }
    retryButton.setVisible(listFailed);
    header.showProvider(settings.getProvider());
    // the model box only with the chat: the setup hint says what is missing
    modelCombo.setVisible(problem == null);
    if (problem == null) {
      if (isShowing()) {
        showModelList(settings, bundle, false);
      }
      if (localServerNotice) {
        localServerNotice = false;
        appendNotice(I18n.format(tr("The AI Assistant was set up to use the local AI server {0}. It can be changed in Preferences &gt; AI."),
                                 AiSettings.DEFAULT_CUSTOM_BASE_URL).replace("&gt;", ">"));
      }
      ((CardLayout) cards.getLayout()).show(cards, CARD_CHAT);
      chatReady = true;
    } else {
      // the messages are shared with HTML labels: turn them into plain text
      setupText.setText(problem.replace("<br>", "\n").replace("&gt;", ">").replace("&lt;", "<").replace("&amp;", "&"));
      ((CardLayout) cards.getLayout()).show(cards, CARD_SETUP);
      chatReady = false;
    }
    updateHeaderButtons();
  }

  /**
   * New Chat and the \u25bc can be used with the chat shown, not while the AI
   * answers; the \u25bc is there with the conversation history on, for a
   * sketch that can keep its conversation (not a read-only example).
   */
  private void updateHeaderButtons() {
    newButton.setEnabled(chatReady && !busy);
    boolean show = AiSettings.load().keepHistory && historyFolder() != null;
    if (historyButton.isVisible() != show) {
      historyButton.setVisible(show);
      historyButton.getParent().revalidate();
      historyButton.getParent().repaint();
    }
    historyButton.setEnabled(chatReady && !busy);
  }

  private static String setupProblem(AiSettings s, HermesBundle bundle) {
    if (!bundle.isInstalled()) {
      return I18n.format(tr("The AI component (Hermes Agent) was not found in:<br>{0}"), bundle.getBundleDir().getAbsolutePath());
    }
    if (!bundle.keyReady(s.getProvider())) {
      return tr("The AI Assistant did not find an API key for the AI model. Please set it in Preferences &gt; AI.");
    }
    if (s.model == null || s.model.trim().isEmpty()) {
      return tr("No AI model is selected. Choose one in Preferences &gt; AI.");
    }
    return null;
  }

  // ------------------------------------------------------------------ local AI server

  /** The saved settings have no API key (the hint the local AI server replaces). */
  private static boolean noApiKey() {
    HermesBundle bundle = HermesBundle.getDefault();
    return bundle.isInstalled() && !bundle.keyReady(AiSettings.load().getProvider()) && !AiPreferencesPanel.isSaving();
  }

  /**
   * Opened without an API key: asks the local AI server (llama.cpp's address)
   * for its models in the background, while the "API key" hint is shown. When
   * it answers, it is saved like OK in Preferences &gt; AI (Custom, that
   * address, no API key, the server's first model); otherwise nothing changes.
   */
  private void checkLocalServer() {
    if (!noApiKey()) {
      return;
    }
    int check = ++localServerCheck;
    Thread t = new Thread(() -> {
      List<String> models = localServerModelList(AiSettings.DEFAULT_CUSTOM_BASE_URL);
      SwingUtilities.invokeLater(() -> {
        if (check != localServerCheck || !isShowing() || models.isEmpty() || !noApiKey()) {
          return;
        }
        localServerNotice = true;
        AiPreferencesPanel.saveLocalServer(AiSettings.DEFAULT_CUSTOM_BASE_URL, models.get(0));
      });
    }, "ai-local-server");
    t.setDaemon(true);
    t.start();
  }

  /** The models an OpenAI-compatible server at this address lists, or none within about 2 seconds. */
  static List<String> localServerModelList(String baseUrl) {
    return localServerModelList(baseUrl, null);
  }

  /** The same with the server's API key (sent when not empty). */
  static List<String> localServerModelList(String baseUrl, String apiKey) {
    List<String> models = new ArrayList<>();
    try {
      java.net.URL url = new java.net.URL(baseUrl.trim().replaceAll("/+$", "") + "/models");
      java.net.HttpURLConnection con = (java.net.HttpURLConnection) url.openConnection(java.net.Proxy.NO_PROXY);
      con.setConnectTimeout(2000);
      con.setReadTimeout(2000);
      if (apiKey != null && !apiKey.trim().isEmpty()) {
        con.setRequestProperty("Authorization", "Bearer " + apiKey.trim());
      }
      try {
        if (con.getResponseCode() != 200) {
          return models;
        }
        try (java.io.InputStream in = con.getInputStream()) {
          for (JsonNode m : new com.fasterxml.jackson.databind.ObjectMapper().readTree(in).path("data")) {
            String id = m.path("id").asText("").trim();
            if (!id.isEmpty() && !models.contains(id)) {
              models.add(id);
            }
          }
        }
      } finally {
        con.disconnect();
      }
    } catch (Exception e) {
      // not running (or not such a server): the "API key" hint stays
    }
    return models;
  }

  /** An automatic model choice is running (shared by all editor windows). */
  private static final java.util.concurrent.atomic.AtomicBoolean pickingModel = new java.util.concurrent.atomic.AtomicBoolean();
  /** The key + provider an automatic choice already failed for, so it is not retried in a loop. */
  private static volatile String pickFailedFor;
  /** Why that choice failed (the endpoint's or the connection's error), or "". */
  private static volatile String pickFailedError = "";

  private static String pickAttempt(AiSettings s, HermesBundle bundle) {
    AiSettings.Provider p = s.getProvider();
    return p.id + "|" + bundle.apiKeyFingerprint(p.apiKeyEnv) + "|" + s.baseUrl;
  }

  /** A key is saved, no model is, and the model list could not be fetched for it. */
  private static boolean modelListFailed(AiSettings s, HermesBundle bundle) {
    boolean modelMissing = s.model == null || s.model.trim().isEmpty();
    return bundle.isInstalled() && modelMissing && bundle.keyReady(s.getProvider())
           && pickAttempt(s, bundle).equals(pickFailedFor);
  }

  /**
   * A key is saved but no model is (e.g. OK was pressed before Test Connection):
   * choose the model the Preferences page would recommend for this key (newest;
   * a flash model for Gemini), save it, and open the chat. Returns true while
   * the choice is running.
   */
  private static boolean pickModelAutomatically(AiSettings s, HermesBundle bundle) {
    AiSettings.Provider p = s.getProvider();
    boolean modelMissing = s.model == null || s.model.trim().isEmpty();
    if (!bundle.isInstalled() || !modelMissing || !bundle.keyReady(p)
        || (p.needsBaseUrl && (s.baseUrl == null || s.baseUrl.trim().isEmpty()))) {
      return false;
    }
    String attempt = pickAttempt(s, bundle);
    if (attempt.equals(pickFailedFor)) {
      return false; // show "could not get the model list" (and Retry) instead of trying again
    }
    if (!pickingModel.compareAndSet(false, true)) {
      return true; // another window is already choosing
    }
    Thread t = new Thread(() -> {
      String model = "";
      String error = "";
      try {
        HermesBundle.ModelList list = bundle.listModels(p.id, bundle.readEnvValue(p.apiKeyEnv), s.baseUrl);
        model = !list.recommended.isEmpty() ? list.recommended : list.models.isEmpty() ? "" : list.models.get(0);
        error = list.error == null ? "" : list.error.trim();
        if (!model.isEmpty()) {
          s.model = model;
          bundle.applySettings(s, null, false); // Hermes' model.default
        }
      } catch (Exception e) {
        model = "";
        error = e.getMessage() == null ? "" : e.getMessage().trim();
      }
      String chosen = model;
      String why = error.length() > 300 ? error.substring(0, 300) + "..." : error;
      SwingUtilities.invokeLater(() -> {
        pickingModel.set(false);
        if (chosen.isEmpty()) {
          pickFailedError = why;
          pickFailedFor = attempt;
        } else if (AiSettings.load().model.trim().isEmpty()) {
          // written to preferences.txt when the IDE quits, like the other settings
          processing.app.PreferencesData.set(AiSettings.PREF_MODEL, chosen);
        }
        AiPreferencesPanel.refreshAllEditors();
      });
    }, "ai-pick-model");
    t.setDaemon(true);
    t.start();
    return true;
  }

  // ------------------------------------------------------------------ model box

  /**
   * The models each key can use, by {@link #pickAttempt} (provider, key, Base
   * URL), shared by all editor windows. A failed list is fetched again when a
   * panel is opened.
   */
  private static final Map<String, CompletableFuture<List<String>>> modelLists = new ConcurrentHashMap<>();

  /** Fills the model box from the list for these settings, fetching it first when needed. */
  private void showModelList(AiSettings settings, HermesBundle bundle, boolean retryFailed) {
    String key = pickAttempt(settings, bundle);
    CompletableFuture<List<String>> list = modelLists.get(key);
    if (list != null && retryFailed && list.isCompletedExceptionally()) {
      modelLists.remove(key, list);
    }
    list = modelLists.computeIfAbsent(key, k -> fetchModels(settings, bundle));
    if (list == shownModels) {
      if (list.isDone() && !list.isCompletedExceptionally()) {
        fillModels(list.join()); // the chosen model may have changed
      }
      return;
    }
    shownModels = list;
    // a new list: the old "no models" line no longer holds (it comes back if this one fails too)
    chatView.removeNote(modelNotice);
    modelNotice = null;
    serverProbe++;
    // until the list arrives: the model in use
    fillModels(java.util.Collections.singletonList(settings.model.trim()));
    CompletableFuture<List<String>> shown = list;
    list.whenComplete((models, error) -> SwingUtilities.invokeLater(() -> {
      if (shownModels != shown) {
        return; // the settings changed meanwhile
      }
      if (error != null) {
        fillModels(java.util.Collections.emptyList());
        if (isLocalServer(settings)) {
          serverNotFound(settings, bundle, false);
        } else {
          chatView.removeNote(modelNotice);
          modelNotice = chatView.addNote(tr("Could not find any models on the network."), false, tr("Retry"), this::retryModelList);
          lastWasAssistantText = false;
        }
      } else {
        fillModels(models);
      }
    }));
  }

  /** Retry in "Could not find any models on the network.": the list is fetched again. */
  private void retryModelList() {
    chatView.removeNote(modelNotice);
    modelNotice = null;
    AiSettings settings = AiSettings.load();
    HermesBundle bundle = HermesBundle.getDefault();
    if (setupProblem(settings, bundle) == null) {
      showModelList(settings, bundle, true);
    }
  }

  // ------------------------------------------------------------------ local AI server not running

  /** How often a local AI server that does not answer is looked for again. */
  private static final int SERVER_PROBE_MS = 3000;

  /** An OpenAI-compatible server on this computer (llama.cpp and the like), not a cloud service. */
  static boolean isLocalServer(AiSettings s) {
    if (!s.getProvider().needsBaseUrl || s.baseUrl == null) {
      return false;
    }
    try {
      String host = new java.net.URL(s.baseUrl.trim()).getHost().toLowerCase(java.util.Locale.ROOT);
      return host.equals("127.0.0.1") || host.equals("localhost") || host.equals("[::1]") || host.equals("::1");
    } catch (java.net.MalformedURLException e) {
      return false;
    }
  }

  /**
   * The local AI server did not answer (the model list, or the check before a
   * message, which then was not sent): says so, and looks for it every 3
   * seconds in the background; once it answers, the model list is shown.
   */
  private void serverNotFound(AiSettings settings, HermesBundle bundle, boolean messageNotSent) {
    chatView.removeNote(modelNotice);
    String text = messageNotSent
                  ? tr("The local AI server {0} does not answer, so the message was not sent. Please start the server. The AI Assistant looks for it every 3 seconds and tells you when it is connected; then press Send again.")
                  : tr("Could not connect to the local AI server {0}. Please start the server. The AI Assistant looks for it every 3 seconds and connects automatically once it runs.");
    modelNotice = appendNotice(I18n.format(text, settings.baseUrl.trim()));
    int probe = ++serverProbe;
    String key = pickAttempt(settings, bundle);
    String url = settings.baseUrl;
    String apiKey = bundle.readEnvValue(settings.getProvider().apiKeyEnv);
    Thread t = new Thread(() -> {
      long next = System.currentTimeMillis() + SERVER_PROBE_MS;
      while (true) {
        long wait = next - System.currentTimeMillis();
        if (wait > 0) {
          try {
            Thread.sleep(wait);
          } catch (InterruptedException e) {
            return;
          }
        }
        if (probe != serverProbe) {
          return; // closed, or another list shown
        }
        next = System.currentTimeMillis() + SERVER_PROBE_MS;
        List<String> models = localServerModelList(url, apiKey);
        if (!models.isEmpty()) {
          SwingUtilities.invokeLater(() -> serverFound(probe, key, models));
          return;
        }
      }
    }, "ai-server-probe");
    t.setDaemon(true);
    t.start();
  }

  /** The local AI server answers again: its models in the model box, and a line that says so. */
  private void serverFound(int probe, String key, List<String> models) {
    if (probe != serverProbe) {
      return;
    }
    serverProbe++;
    AiSettings settings = AiSettings.load();
    HermesBundle bundle = HermesBundle.getDefault();
    if (!pickAttempt(settings, bundle).equals(key) || setupProblem(settings, bundle) != null) {
      return; // the settings changed meanwhile
    }
    chatView.removeNote(modelNotice);
    modelNotice = null;
    modelLists.put(key, CompletableFuture.completedFuture(models));
    showModelList(settings, bundle, false);
    appendNotice(I18n.format(tr("Connected to the local AI server {0}."), settings.baseUrl.trim()));
  }

  /**
   * Opened with a local AI server whose model list was fetched before: it may
   * have been stopped since, so a quick look; when it does not answer, the
   * same as a list that failed (says so, looked for every 3 seconds).
   */
  private void checkServerOnOpen(AiSettings settings, HermesBundle bundle) {
    CompletableFuture<List<String>> list = shownModels;
    if (!isLocalServer(settings) || list == null || !list.isDone() || list.isCompletedExceptionally()) {
      return; // fetched now: a failure says so itself
    }
    int probe = serverProbe;
    String url = settings.baseUrl;
    String apiKey = bundle.readEnvValue(settings.getProvider().apiKeyEnv);
    Thread t = new Thread(() -> {
      boolean running = !localServerModelList(url, apiKey).isEmpty();
      SwingUtilities.invokeLater(() -> {
        if (!running && probe == serverProbe && shownModels == list && isShowing()) {
          serverNotFound(settings, bundle, false);
        }
      });
    }, "ai-server-check");
    t.setDaemon(true);
    t.start();
  }

  /** "Could not connect ..., the message was not sent." (a cloud service, a Custom server elsewhere), or null. */
  private Component sendNotice;

  /**
   * Before a message: a quick look whether the AI service can be reached (at
   * most about 2 seconds on this computer, 3 elsewhere), so the message does
   * not wait for Hermes' retries (minutes) when the network is down or the
   * server was not started. Send goes on when it answers. A server on this
   * computer must list its models, and is looked for every 3 seconds when it
   * does not; others (the company network, cloud services) need only accept
   * the connection (see {@link ServerCheck}).
   */
  private void checkServerThenSend(AiSettings settings, HermesBundle bundle) {
    boolean local = isLocalServer(settings);
    boolean custom = settings.getProvider().needsBaseUrl;
    String address = ServerCheck.address(settings);
    String service = custom ? ServerCheck.host(address) : settings.getProvider().label;
    checkingServer = true;
    sendButton.setEnabled(false);
    statusLabel.setText(local ? tr("Checking the local AI server...")
                        : custom ? tr("Checking the AI server...") : I18n.format(tr("Checking the connection to {0}..."), service),
                        System.nanoTime());
    String apiKey = bundle.readEnvValue(settings.getProvider().apiKeyEnv);
    Thread t = new Thread(() -> {
      boolean ok = local ? !localServerModelList(address, apiKey).isEmpty() : ServerCheck.reachable(address);
      SwingUtilities.invokeLater(() -> {
        checkingServer = false;
        sendButton.setEnabled(true);
        statusLabel.setText(" ");
        chatView.removeNote(sendNotice);
        sendNotice = null;
        if (!ok && local) {
          serverNotFound(settings, bundle, true);
          return;
        }
        if (!ok && custom) {
          sendNotice = appendNotice(I18n.format(tr("Could not connect to the AI server {0}, so the message was not sent. Please check the network connection and that the server is running, then press Send again."),
                                                address));
          return;
        }
        if (!ok) {
          sendNotice = appendNotice(I18n.format(tr("Could not connect to {0} ({1}), so the message was not sent. Please check the network connection, then press Send again."),
                                                service, ServerCheck.host(address)));
          return;
        }
        serverChecked = true;
        try {
          send();
        } finally {
          serverChecked = false;
        }
      });
    }, "ai-server-check");
    t.setDaemon(true);
    t.start();
  }

  /**
   * OK in Preferences: every model list is fetched again the next time a panel
   * shows it, a good one too (the same key may work again: renewed, topped up,
   * the network back), and a failed automatic model choice is tried again.
   * Call it once the new settings are written, so the lists use the new key.
   */
  static void forgetModelLists() {
    modelLists.clear();
    pickFailedFor = null;
    pickFailedError = "";
  }

  private static CompletableFuture<List<String>> fetchModels(AiSettings settings, HermesBundle bundle) {
    AiSettings.Provider p = settings.getProvider();
    String baseUrl = settings.baseUrl;
    return CompletableFuture.supplyAsync(() -> {
      HermesBundle.ModelList list;
      try {
        list = bundle.listModels(p.id, bundle.readEnvValue(p.apiKeyEnv), baseUrl);
      } catch (IOException | InterruptedException e) {
        throw new CompletionException(e);
      }
      if (list.models.isEmpty()) {
        throw new IllegalStateException(list.error == null ? "no models" : list.error);
      }
      return list.models;
    });
  }

  /** Shows these models (and the chosen one, when the list misses it) in the model box. */
  private void fillModels(List<String> models) {
    AiSettings settings = AiSettings.load();
    String current = settings.model.trim();
    List<String> items = new ArrayList<>(models);
    if (!items.isEmpty() && !current.isEmpty() && !items.contains(current)) {
      items.add(0, current);
    }
    fillingModels = true;
    try {
      modelCombo.setModel(new DefaultComboBoxModel<>(items.toArray(new String[0])));
      modelCombo.setSelectedItem(items.contains(current) ? current : null);
    } finally {
      fillingModels = false;
    }
    modelCombo.setToolTipText(items.contains(current) ? settings.getProvider().label + " / " + current : null);
    modelCombo.setEnabled(!busy && !items.isEmpty());
    modelCombo.revalidate(); // its width follows the longest name
  }

  /**
   * A model was chosen: saved for every window. The conversation switches to
   * it with the next message and keeps what was said (session/set_model).
   */
  private void modelChosen() {
    Object item = modelCombo.getSelectedItem();
    if (fillingModels || item == null) {
      return;
    }
    String model = item.toString().trim();
    if (model.isEmpty() || model.equals(AiSettings.load().model.trim())) {
      return;
    }
    AiPreferencesPanel.saveModel(model);
  }

  // ------------------------------------------------------------------ saved conversation

  /**
   * Where the conversations of this sketch are kept (data\.ai); null for a
   * read-only sketch. An untitled sketch keeps them in its temporary folder:
   * gone when the IDE quits, unless the sketch is saved (Save As copies them).
   */
  private File historyFolder() {
    Sketch sketch = editor.getSketch();
    SketchController controller = editor.getSketchController();
    if (sketch == null || controller == null || controller.isReadOnly()) {
      return null;
    }
    return ChatHistory.fileFor(sketch).getParentFile();
  }

  /** The current conversation's file (chat.json), or null. */
  private File currentHistoryFile() {
    Sketch sketch = editor.getSketch();
    return historyFolder() == null ? null : ChatHistory.fileFor(sketch);
  }

  /** The file of the conversation shown: chat.json, or the kept one chosen in the history menu; or null. */
  private File historyFile() {
    File dir = historyFolder();
    if (dir == null) {
      return null;
    }
    return shownBackup == null ? ChatHistory.fileFor(editor.getSketch()) : new File(dir, shownBackup);
  }

  /**
   * Shows the conversation saved in the sketch, once, when the panel first
   * appears. The AI continues it with the next message when the AI settings
   * are still the ones it was made with.
   */
  private void loadHistory() {
    if (historyLoaded || editor.getSketch() == null || busy) {
      return;
    }
    historyLoaded = true;
    File file = historyFile();
    ChatHistory saved = file == null ? null : ChatHistory.load(file);
    if (saved == null || saved.entries.isEmpty()) {
      return;
    }
    showSaved(saved);
  }

  /**
   * Shows a saved conversation (the current one, or a kept one); the AI
   * continues it with the next message when the AI settings are still the
   * ones it was made with.
   */
  private void showSaved(ChatHistory saved) {
    history = saved;
    historyDirty = false;
    if (shownBackup != null) {
      String when = ChatHistory.backupTime(shownBackup);
      showHistory(I18n.format(tr("History: {0}"), when == null ? shownBackup : when));
    } else {
      String when = saved.updated > 0
                    ? new java.text.SimpleDateFormat("yyyy-MM-dd HH:mm").format(new java.util.Date(saved.updated)) : "";
      showHistory(I18n.format(tr("Previous conversation: {0}"), when));
    }
    if (saved.sessionId != null && saved.sameAi(AiSettings.load())) {
      resumeSessionId = saved.sessionId;
    } else if (saved.sessionId != null) {
      recording = false;
      appendInfo(tr("The AI settings changed since then, so the AI does not remember the conversation above. The next message starts a new conversation."));
      recording = true;
    }
  }

  /** Saves the conversation in the sketch; called after every turn and when the window closes. */
  private void saveHistory() {
    File file = historyFile();
    if (file == null || !historyDirty || history.entries.isEmpty()) {
      return;
    }
    historyDirty = false;
    // without a session (Hermes did not start) the saved one is kept for the next try
    if (sessionId != null) {
      history.sessionId = sessionId;
      history.aiSignature = sessionAi;
      history.board = sessionBoard == null ? "" : sessionBoard;
    }
    history.sketchFolder = editor.getSketch().getFolder().getAbsolutePath();
    history.updated = System.currentTimeMillis();
    if (history.trim() && !busy) {
      showHistory(null); // the screen keeps the same messages as the file
    }
    try {
      history.save(file);
    } catch (IOException e) {
      System.err.println("Could not save the AI conversation " + file + ": " + e);
    }
  }

  /** Everything that needs a new Hermes process when it changes, the API key included. */
  private static String sessionSignature(AiSettings s, HermesBundle bundle) {
    return s.processSignature() + "|" + bundle.apiKeyFingerprint(s.getProvider().apiKeyEnv);
  }

  private void openSettings() {
    cc.arduino.view.preferences.Preferences dialog = new cc.arduino.view.preferences.Preferences(editor, base);
    dialog.selectAiTab();
    dialog.setLocationRelativeTo(editor);
    dialog.setVisible(true);
  }

  /** Called after Preferences were saved. */
  public void settingsChanged() {
    refreshSetupState();
    AiSettings s = AiSettings.load();
    HermesBundle bundle = HermesBundle.getDefault();
    // the conversation history turned off: back to the current conversation (after the answer, if one runs)
    if (!s.keepHistory && shownBackup != null && !busy) {
      openConversation(null);
    }
    if (client != null && !busy && !sessionSignature(s, bundle).equals(sessionSettings)) {
      // The next message starts Hermes again with the new settings.
      shutdownClient();
      if (setupProblem(s, bundle) == null) {
        appendInfo(tr("AI settings changed. The next message starts a new conversation."));
      }
    }
  }

  public boolean isBusy() {
    return busy;
  }

  // ------------------------------------------------------------------ actions

  public void focusInput() {
    input.requestFocusInWindow();
  }

  /** The model waits, thinks or answers (no tool is running): shown in the status line, counted from the change. */
  private void modelDoes(String what) {
    if (!what.equals(phase) || !runningTools.isEmpty()) {
      runningTools.clear();
      phase = what;
      phaseSince = System.nanoTime();
    }
    showActivity();
  }

  /** The model sent something: it waits again when nothing more comes. */
  private void modelSends(String what) {
    if (!busy) {
      return;
    }
    modelDoes(what);
    quietTimer.restart();
  }

  private void toolStarted(String id, String line) {
    quietTimer.stop();
    runningTools.remove(id); // the newest one is the last
    runningTools.put(id, new RunningTool(line));
    showActivity();
  }

  private void toolEnded(String id) {
    if (runningTools.remove(id) == null) {
      return;
    }
    if (runningTools.isEmpty()) {
      phase = ""; // counts anew
      modelDoes(tr("Waiting for the model..."));
    } else {
      showActivity();
    }
  }

  private void showActivity() {
    if (!busy || stopRequested || askingPermission) {
      return; // nothing runs, or "Stopping..." or "Waiting for your confirmation..." stays
    }
    RunningTool tool = null;
    for (RunningTool t : runningTools.values()) {
      tool = t;
    }
    if (tool != null) {
      statusLabel.setText(tool.line, tool.since);
    } else {
      statusLabel.setText(phase, phaseSince);
    }
  }

  /** While the AI answers, Send becomes Stop; it is Send again once the turn has ended. */
  private void setBusy(boolean b, String status) {
    busy = b;
    quietTimer.setRepeats(false);
    quietTimer.stop();
    runningTools.clear();
    phase = status == null ? "" : status;
    phaseSince = System.nanoTime();
    stopRequested = false;
    sendButton.setText(b ? tr("Stop") : tr("Send"));
    sendButton.setIcon(b ? stopIcon : playIcon);
    // Hermes switches models only between turns
    modelCombo.setEnabled(!b && modelCombo.getItemCount() > 0);
    // New Chat and the \u25bc wait for the answer too
    updateHeaderButtons();
    if (status == null) {
      statusLabel.setText(" ");
    } else {
      statusLabel.setText(status, phaseSince);
    }
  }

  private void send() {
    String text = input.getText().trim();
    if (text.isEmpty() || busy || checkingServer) {
      return;
    }
    AiSettings settings = AiSettings.load();
    HermesBundle bundle = HermesBundle.getDefault();
    String problem = setupProblem(settings, bundle);
    if (problem != null) {
      refreshSetupState();
      return;
    }
    if (!serverChecked && ServerCheck.address(settings) != null) {
      checkServerThenSend(settings, bundle);
      return;
    }
    if (!prepareSketch()) {
      return;
    }
    Sketch sketch = editor.getSketch();
    File folder = sketch.getFolder();

    // Everything that touches IDE state is read here, on the event thread.
    boolean restart = client == null || !client.isAlive()
                      || !sessionSignature(settings, bundle).equals(sessionSettings);
    boolean newSession = restart || sessionId == null || !folder.equals(sessionFolder);
    if (newSession && sessionId != null && !folder.equals(sessionFolder)) {
      appendInfo(tr("The sketch folder changed, so a new conversation was started."));
    }
    // continue the conversation saved in the sketch (only as the first session of this window)
    String resume = newSession && sessionId == null ? resumeSessionId : null;
    if (resume != null && !history.sameAi(settings)) {
      appendInfo(tr("The AI settings changed since then, so the AI does not remember the conversation above. The next message starts a new conversation."));
      resume = null;
    }
    resumeSessionId = null;
    List<String> blocks = new ArrayList<>();
    String board = AiContextBuilder.boardKey();
    if (newSession || !contextSent) {
      blocks.add(AiContextBuilder.build(sketch));
    } else if (!board.equals(sessionBoard)) {
      blocks.add(AiContextBuilder.boardChanged());
    }
    blocks.add(text);

    input.setText("");
    appendUser(text, MessageFooter.now());
    editToolCalls.clear();
    toolCallTitles.clear();
    answeredThisTurn.clear();
    setBusy(true, restart ? tr("Starting the AI...") : tr("Waiting for the model..."));

    AcpClient currentClient = restart ? null : client;
    String currentSession = newSession ? null : sessionId;
    String currentModel = newSession ? null : sessionModel;
    if (restart) {
      shutdownClient();
    }
    String resumeId = resume;
    Thread worker = new Thread(() -> runTurn(bundle, settings, folder, currentClient, currentSession, currentModel,
                                             resumeId, board, blocks), "ai-turn");
    worker.setDaemon(true);
    worker.start();
  }

  /**
   * "Attach the compile error messages": the console's error output (stderr)
   * goes into the message box, after what is there, with a request to fix it
   * at the end; the user can change it before sending. Very long output is cut
   * after the first lines (the first errors are the ones that matter).
   */
  private void attachCompileErrors() {
    chatView.removeNote(errorsNotice);
    errorsNotice = null;
    // the console's error output without blank lines around it
    String errors = editor.getConsoleErrorText().replaceAll("\\s+$", "").replaceAll("^(\\s*\\n)+", "");
    if (errors.trim().isEmpty()) {
      errorsNotice = appendNotice(tr("There are no compile error messages in the console below the editor."));
      return;
    }
    String[] lines = errors.split("\\r?\\n", -1);
    StringBuilder pasted = new StringBuilder();
    int kept = 0;
    for (String line : lines) {
      if (kept == MAX_ERROR_LINES || pasted.length() + line.length() > MAX_ERROR_CHARS) {
        break;
      }
      pasted.append(line).append('\n');
      kept++;
    }
    if (kept == 0) {
      // the first line alone is too long
      pasted.append(lines[0], 0, MAX_ERROR_CHARS).append('\n');
      kept = 1;
    }
    if (kept < lines.length) {
      pasted.append(I18n.format(tr("... ({0} more lines not pasted)"), lines.length - kept)).append('\n');
    }
    pasted.append('\n').append(tr("Please help me fix the compile errors."));
    String before = input.getText().replaceAll("\\s+$", "");
    input.setText(before.isEmpty() ? pasted.toString() : before + "\n\n" + pasted);
    input.setCaretPosition(input.getDocument().getLength());
    input.requestFocusInWindow();
  }

  /**
   * Makes sure the AI works on the files the user sees: unsaved changes are
   * saved, and a read-only example must first be saved somewhere else.
   */
  private boolean prepareSketch() {
    SketchController controller = editor.getSketchController();
    if (controller.isReadOnly()) {
      int r = JOptionPane.showConfirmDialog(editor,
          tr("This sketch is read-only (for example a built-in example), so the AI cannot change it.\nSave a copy of the sketch first?"),
          tr("AI Assistant"), JOptionPane.YES_NO_OPTION, JOptionPane.QUESTION_MESSAGE);
      return r == JOptionPane.YES_OPTION && editor.handleSaveAs();
    }
    Sketch sketch = editor.getSketch();
    if (sketch.isModified()) {
      try {
        if (controller.isUntitled()) {
          // An untitled sketch already lives in a temporary folder: save there
          // without asking for a name.
          sketch.save();
        } else if (!editor.handleSave(true)) {
          return false;
        }
      } catch (IOException e) {
        appendError(tr("Could not save the sketch: ") + e.getMessage());
        return false;
      }
    }
    return true;
  }

  /** Stop was pressed before the message was sent. */
  private static class TurnStopped extends Exception {
  }

  private void checkStop() throws TurnStopped {
    if (stopRequested) {
      throw new TurnStopped();
    }
  }

  /**
   * Runs on a background thread. A null client means start Hermes first; a
   * null session id means create a new conversation first. sessionModel is
   * the model the session uses, or null when not known.
   */
  private void runTurn(HermesBundle bundle, AiSettings settings, File folder, AcpClient c,
                       String sid, String sessionModel, String resumeId, String board, List<String> blocks) {
    try {
      AiPreferencesPanel.waitForPendingSave();
      if (c == null) {
        try {
          bundle.ensureIdeConfig(settings);
        } catch (IOException e) {
          System.err.println("Could not write the AI settings: " + e.getMessage());
        }
        try {
          bundle.copyIdeDefaults();
        } catch (IOException e) {
          System.err.println("Could not copy the AI's SOUL.md / memory files: " + e.getMessage());
        }
        c = new AcpClient(this);
        c.start(bundle, folder);
        AcpClient started = c;
        onEdt(() -> client = started);
        c.initialize("86Duino IDE", BaseNoGui.VERSION_NAME_LONG).get(120, TimeUnit.SECONDS);
      }
      checkStop();
      if (sid == null) {
        // the conversation saved in the sketch first: Hermes keeps it in the AI workspace
        JsonNode loaded = resumeId != null ? resumeSession(c, resumeId, folder) : null;
        if (loaded != null) {
          sid = resumeId;
          sessionModel = currentModel(loaded);
          // the saved session keeps its old mode: use today's setting
          c.setMode(sid, settings.confirmEdits ? "default" : "accept_edits").get(30, TimeUnit.SECONDS);
        } else {
          if (resumeId != null) {
            onEdt(() -> appendInfo(tr("The AI could not continue the previous conversation (it is not in this AI workspace), so the AI does not remember the conversation above. A new conversation was started.")));
          }
          JsonNode res = c.newSession(folder).get(120, TimeUnit.SECONDS);
          sid = res.path("sessionId").asText(null);
          if (sid == null) {
            throw new IOException("Hermes did not create a session");
          }
          sessionModel = currentModel(res);
          if (!settings.confirmEdits) {
            c.setMode(sid, "accept_edits").get(30, TimeUnit.SECONDS);
          }
        }
        String newSid = sid;
        String signature = sessionSignature(settings, bundle);
        String ai = ChatHistory.aiSignature(settings);
        onEdt(() -> {
          sessionId = newSid;
          sessionFolder = folder;
          sessionSettings = signature;
          sessionAi = ai;
          contextSent = false;
        });
      }
      checkStop();
      // the model chosen since (in any window), or one the session was not made with
      String model = settings.model.trim();
      if (!sameModel(sessionModel, model)) {
        onEdt(() -> modelDoes(tr("Switching the model...")));
        // "provider:model" when the name itself has a colon (Ollama's "qwen:7b" would read as a provider)
        String modelId = model.contains(":") ? settings.getProvider().id + ":" + model : model;
        try {
          c.setModel(sid, modelId).get(120, TimeUnit.SECONDS);
        } catch (ExecutionException e) {
          Throwable why = e.getCause() != null ? e.getCause() : e;
          String msg = why.getMessage() == null ? why.toString() : why.getMessage();
          onEdt(() -> {
            finishTurn();
            appendError(I18n.format(tr("Could not switch to the model {0}: {1}"), model, msg)
                        + "\n" + tr("Choose another model below."));
          });
          return;
        }
        // a session that was just made silently gets the chosen model
        boolean announce = sessionModel != null;
        onEdt(() -> {
          this.sessionModel = model;
          if (announce) {
            appendInfo(I18n.format(tr("Switched to the model {0}."), model));
          }
        });
      } else {
        onEdt(() -> this.sessionModel = model);
      }
      checkStop();
      onEdt(() -> modelDoes(tr("Waiting for the model...")));
      turnClient = c;
      turnSession = sid;
      CompletableFuture<JsonNode> answer = c.prompt(sid, blocks);
      if (stopRequested) {
        c.cancel(sid); // Stop was pressed just before the message went out
      }
      JsonNode result = answer.get();
      String stopReason = result.path("stopReason").asText("");
      onEdt(() -> {
        contextSent = true;
        sessionBoard = board;
        finishTurn();
        if ("cancelled".equals(stopReason)) {
          appendInfo(tr("Stopped."));
        } else if ("max_tokens".equals(stopReason) || "max_turn_requests".equals(stopReason)) {
          appendInfo(tr("The AI stopped because it reached its limit."));
        }
      });
    } catch (TurnStopped e) {
      onEdt(() -> {
        finishTurn();
        appendInfo(tr("Stopped."));
      });
    } catch (ExecutionException e) {
      failTurn(e.getCause() != null ? e.getCause() : e);
    } catch (Exception e) {
      failTurn(e);
    }
  }

  /**
   * Asks Hermes to continue a saved session. Its history replay is not shown:
   * the panel already shows the saved conversation. Null when Hermes does not
   * have the session (another computer or AI workspace) or cannot load it.
   */
  private JsonNode resumeSession(AcpClient c, String id, File folder) {
    replaying = true;
    try {
      JsonNode res = c.loadSession(id, folder).get(120, TimeUnit.SECONDS);
      // an unknown session is answered with null or {} (a loaded one lists its modes and models)
      return res != null && res.isObject() && res.size() > 0 ? res : null;
    } catch (Exception e) {
      System.err.println("Could not continue the AI conversation " + id + ": " + e);
      return null;
    } finally {
      replaying = false;
    }
  }

  /** The model of a session/new or session/load answer ("provider:model"), or null. */
  private static String currentModel(JsonNode res) {
    String id = res.path("models").path("currentModelId").asText("");
    return id.isEmpty() ? null : id;
  }

  /** The session's model (plain, or "provider:model" as Hermes reports it) is this model. */
  private static boolean sameModel(String sessionModel, String model) {
    return sessionModel != null && (sessionModel.equals(model) || sessionModel.endsWith(":" + model));
  }

  private void failTurn(Throwable t) {
    onEdt(() -> {
      finishTurn();
      String msg = t.getMessage() == null ? t.toString() : t.getMessage();
      appendError(tr("The AI request failed: ") + msg);
      appendInfo(I18n.format(tr("Details are in the log file: {0}"), HermesBundle.getDefault().getLogFile().getAbsolutePath()));
    });
  }

  private void finishTurn() {
    turnClient = null;
    turnSession = null;
    setBusy(false, null);
    String now = MessageFooter.now();
    historyDirty |= history.answerEnded(now);
    chatView.setAnswerTime(now);
    chatView.answerDone(); // its code blocks are complete now
    lastWasAssistantText = false;
    reloadSketchFromDisk();
    // after the lines the caller adds ("Stopped.", errors)
    SwingUtilities.invokeLater(() -> {
      saveHistory();
      // the conversation history was turned off during the answer
      if (shownBackup != null && !busy && !AiSettings.load().keepHistory) {
        openConversation(null);
      }
    });
  }

  /**
   * Stops the turn. Before the message is sent (Hermes still starting) the
   * turn thread stops at its next step. Pressing Stop again sends another cancel.
   */
  private void stop() {
    if (!busy) {
      return;
    }
    boolean again = stopRequested;
    stopRequested = true;
    AcpClient c = turnClient;
    String sid = turnSession;
    if (c != null && sid != null) {
      c.cancel(sid);
    }
    if (!again) {
      statusLabel.setText(tr("Stopping..."), System.nanoTime());
    }
  }

  /**
   * New Chat. With the conversation history on, the current conversation
   * (chat.json) is kept as chat_backup_(time).json, to be opened again from
   * the \u25bc, and nothing is asked; with it off (or for a read-only sketch)
   * it is thrown away, after asking.
   */
  private void newConversation() {
    if (busy) {
      return; // the button waits for the answer
    }
    File current = currentHistoryFile();
    boolean keep = current != null && AiSettings.load().keepHistory;
    if (!keep && !chatView.isEmpty() && !confirmNewConversation()) {
      return;
    }
    saveHistory(); // the conversation shown, as it is now (the current one or a kept one)
    boolean wasKept = shownBackup != null;
    File kept = keep ? ChatHistory.backup(current) : null;
    shownBackup = null;
    sessionId = null;
    contextSent = false;
    chatView.clear();
    lastWasAssistantText = false;
    statusLabel.setText(" ");
    history = new ChatHistory();
    historyDirty = false;
    resumeSessionId = null;
    if (current != null && !keep) {
      ChatHistory.delete(current); // the saved conversation goes too
    }
    if (kept != null) {
      String when = ChatHistory.backupTime(kept.getName());
      if (wasKept) {
        // a kept conversation was shown: say which one was put away
        appendNotice(I18n.format(tr("The current conversation was kept as \"{0}\". It can be opened again from the \u25bc beside New Chat."),
                                 when == null ? kept.getName() : when));
      } else if (!PreferencesData.getBoolean(PREF_HISTORY_HINT, false)) {
        PreferencesData.setBoolean(PREF_HISTORY_HINT, true);
        appendNotice(tr("The previous conversation was kept. It can be opened again from the \u25bc beside New Chat."));
      }
    }
    focusInput();
  }

  /**
   * Shows the current conversation (null) or a kept one (a chat_backup_*.json
   * name), as it is saved; the conversation shown so far is saved first. The
   * next message continues the conversation shown, in its own file.
   */
  private void openConversation(String backup) {
    if (busy || java.util.Objects.equals(backup, shownBackup)) {
      return;
    }
    saveHistory();
    shownBackup = backup;
    sessionId = null; // the next message continues the conversation shown (or starts one)
    contextSent = false;
    resumeSessionId = null;
    history = new ChatHistory();
    historyDirty = false;
    chatView.clear();
    lastWasAssistantText = false;
    statusLabel.setText(" ");
    File file = historyFile();
    ChatHistory saved = file == null ? null : ChatHistory.load(file);
    if (saved != null && !saved.entries.isEmpty()) {
      showSaved(saved);
    } else if (backup != null) {
      showSaved(saved == null ? new ChatHistory() : saved); // its title, at least
    }
    focusInput();
  }

  /**
   * The \u25bc: "Current conversation" first, then the kept conversations, the
   * newest first, the one shown checked. At most {@link #HISTORY_ROWS} rows,
   * more scroll, so the menu never runs off the screen.
   */
  private void showHistoryMenu() {
    File dir = historyFolder();
    if (dir == null || busy) {
      return;
    }
    List<String> names = new ArrayList<>();
    List<String> labels = new ArrayList<>();
    names.add(null);
    labels.add(tr("Current conversation"));
    for (File f : ChatHistory.backups(dir)) {
      names.add(f.getName());
      labels.add(backupLabel(f));
    }
    javax.swing.JList<String> list = new javax.swing.JList<>(labels.toArray(new String[0]));
    list.setFont(AiTheme.inPanelFont(new JLabel().getFont()));
    list.setSelectionMode(javax.swing.ListSelectionModel.SINGLE_SELECTION);
    list.setVisibleRowCount(Math.min(labels.size(), HISTORY_ROWS));
    int shown = Math.max(0, names.indexOf(shownBackup));
    int mark = textHeight(list.getFont(), "M");
    javax.swing.Icon check = new AiWidgets.ShapeIcon(AiWidgets.Shape.CHECK, mark);
    javax.swing.Icon none = new javax.swing.Icon() {
      @Override
      public void paintIcon(Component c, Graphics g, int x, int y) {
      }

      @Override
      public int getIconWidth() {
        return mark;
      }

      @Override
      public int getIconHeight() {
        return mark;
      }
    };
    list.setCellRenderer(new javax.swing.DefaultListCellRenderer() {
      @Override
      public Component getListCellRendererComponent(javax.swing.JList<?> l, Object value, int index,
                                                    boolean selected, boolean focused) {
        JLabel c = (JLabel) super.getListCellRendererComponent(l, value, index, selected, false);
        c.setIcon(index == shown ? check : none);
        c.setIconTextGap(Theme.scale(6));
        c.setBorder(BorderFactory.createEmptyBorder(Theme.scale(4), Theme.scale(8), Theme.scale(4), Theme.scale(12)));
        return c;
      }
    });
    JScrollPane scroll = new JScrollPane(list, JScrollPane.VERTICAL_SCROLLBAR_AS_NEEDED,
                                         JScrollPane.HORIZONTAL_SCROLLBAR_NEVER);
    scroll.setBorder(null);
    // the "Delete" menu of a right-clicked kept conversation, while it is open
    javax.swing.JPopupMenu[] deleteMenu = new javax.swing.JPopupMenu[1];
    // Swing keeps one popup menu open at a time: this one stays open under "Delete"
    boolean[] underDelete = new boolean[1];
    javax.swing.JPopupMenu menu = new KeptOpenPopup(underDelete);
    menu.setLayout(new BorderLayout());
    menu.add(scroll, BorderLayout.CENTER);
    // the row under the mouse is marked; a click opens it, a right click on a
    // kept conversation offers "Delete"
    java.awt.event.MouseAdapter mouse = new java.awt.event.MouseAdapter() {
      private int rowAt(java.awt.Point p) {
        int i = list.locationToIndex(p);
        return i >= 0 && list.getCellBounds(i, i).contains(p) ? i : -1;
      }

      private boolean deleteMenuShown() {
        return deleteMenu[0] != null && deleteMenu[0].isVisible();
      }

      @Override
      public void mouseMoved(java.awt.event.MouseEvent e) {
        int i = rowAt(e.getPoint());
        if (i >= 0 && i != list.getSelectedIndex() && !deleteMenuShown()) {
          list.setSelectedIndex(i);
        }
      }

      @Override
      public void mouseReleased(java.awt.event.MouseEvent e) {
        int i = rowAt(e.getPoint());
        if (i >= 0 && SwingUtilities.isLeftMouseButton(e)) {
          javax.swing.MenuSelectionManager.defaultManager().clearSelectedPath(); // the "Delete" menu too
          menu.setVisible(false);
          openConversation(names.get(i));
        } else if (i > 0 && SwingUtilities.isRightMouseButton(e)) {
          list.setSelectedIndex(i);
          String name = names.get(i);
          String label = labels.get(i);
          if (deleteMenuShown()) {
            deleteMenu[0].setVisible(false);
          }
          javax.swing.JPopupMenu del = new javax.swing.JPopupMenu();
          javax.swing.JMenuItem item = new javax.swing.JMenuItem(tr("Delete"));
          item.setFont(list.getFont());
          // after the menus are gone
          item.addActionListener(ev -> {
            del.setVisible(false); // closed already when clicked; not when chosen another way
            SwingUtilities.invokeLater(() -> deleteKeptConversation(name, label));
          });
          del.add(item);
          // "Delete" chosen, Esc or a click elsewhere: both menus close (a click on
          // another conversation opens it, as without "Delete")
          del.addPopupMenuListener(new javax.swing.event.PopupMenuListener() {
            @Override
            public void popupMenuWillBecomeInvisible(javax.swing.event.PopupMenuEvent pe) {
              underDelete[0] = false;
              SwingUtilities.invokeLater(() -> menu.setVisible(false));
            }

            @Override
            public void popupMenuWillBecomeVisible(javax.swing.event.PopupMenuEvent pe) {
            }

            @Override
            public void popupMenuCanceled(javax.swing.event.PopupMenuEvent pe) {
            }
          });
          deleteMenu[0] = del;
          underDelete[0] = true;
          del.show(list, e.getX(), e.getY());
        }
      }
    };
    list.addMouseListener(mouse);
    list.addMouseMotionListener(mouse);
    list.getInputMap().put(javax.swing.KeyStroke.getKeyStroke(KeyEvent.VK_ENTER, 0), "open");
    list.getActionMap().put("open", new javax.swing.AbstractAction() {
      @Override
      public void actionPerformed(java.awt.event.ActionEvent e) {
        int i = list.getSelectedIndex();
        if (i >= 0) {
          javax.swing.MenuSelectionManager.defaultManager().clearSelectedPath();
          menu.setVisible(false);
          openConversation(names.get(i));
        }
      }
    });
    list.setSelectedIndex(shown);
    Dimension size = menu.getPreferredSize();
    // under the \u25bc, its right edge at the button's
    menu.show(historyButton, historyButton.getWidth() - size.width, historyButton.getHeight());
    // the one shown about in the middle, with those around it; only now the list has its size
    int first = Math.max(0, Math.min(shown - HISTORY_ROWS / 2, labels.size() - HISTORY_ROWS));
    scroll.getViewport().setViewPosition(list.indexToLocation(first));
    list.requestFocusInWindow();
  }

  /** The history menu: it stays open while {@code underDelete[0]} is set (its "Delete" menu is open over it). */
  private static final class KeptOpenPopup extends javax.swing.JPopupMenu {
    private final boolean[] underDelete;

    KeptOpenPopup(boolean[] underDelete) {
      this.underDelete = underDelete;
    }

    @Override
    public void menuSelectionChanged(boolean included) {
      if (!included && underDelete[0]) {
        return;
      }
      super.menuSelectionChanged(included);
    }
  }

  /**
   * "Delete" on a kept conversation in the history menu: asks ("No" is the
   * default), then deletes its chat_backup_*.json. Shown at that moment, the
   * current conversation is shown instead. The AI workspace keeps the
   * conversation (a sketch saved with Save As may continue it).
   */
  private void deleteKeptConversation(String name, String label) {
    if (busy) {
      return;
    }
    Object[] options = {javax.swing.UIManager.getString("OptionPane.yesButtonText"),
                        javax.swing.UIManager.getString("OptionPane.noButtonText")};
    // over the AI panel, where the menu was
    int answer = JOptionPane.showOptionDialog(this,
        I18n.format(tr("Delete the conversation \"{0}\"?\nIt cannot be undone."), label),
        tr("Delete Conversation"), JOptionPane.YES_NO_OPTION, JOptionPane.WARNING_MESSAGE, null, options, options[1]);
    File dir = historyFolder();
    if (answer != 0 || dir == null || busy) {
      return;
    }
    if (name.equals(shownBackup)) {
      historyDirty = false; // nothing to save in a file about to go
      openConversation(null);
    }
    File file = new File(dir, name);
    if (file.isFile() && !file.delete()) {
      appendNotice(I18n.format(tr("Could not delete {0}."), file.getAbsolutePath()));
    }
  }

  /** A kept conversation in the history menu: when it was put away, and the start of its first question. */
  private static String backupLabel(File f) {
    String key = f.getAbsolutePath() + "|" + f.lastModified();
    String label = backupLabels.get(key);
    if (label != null) {
      return label;
    }
    String when = ChatHistory.backupTime(f.getName());
    label = when == null ? f.getName() : when;
    ChatHistory saved = ChatHistory.load(f);
    String question = saved == null ? "" : saved.firstQuestion();
    if (!question.isEmpty()) {
      int max = 20;
      if (question.codePointCount(0, question.length()) > max) {
        question = question.substring(0, question.offsetByCodePoints(0, max)) + "\u2026";
      }
      label += "  " + question;
    }
    backupLabels.put(key, label);
    return label;
  }

  /** New Chat throws the conversation away for good: ask first, with "No" as the default button. */
  private boolean confirmNewConversation() {
    String message = historyFile() != null
        ? tr("Starting a new conversation deletes the conversation saved in this sketch, and the AI will not remember it.\nContinue?")
        : tr("Starting a new conversation clears the current conversation, and the AI will not remember it.\nContinue?");
    Object[] options = {javax.swing.UIManager.getString("OptionPane.yesButtonText"),
                        javax.swing.UIManager.getString("OptionPane.noButtonText")};
    int answer = JOptionPane.showOptionDialog(editor, message, tr("New Chat"), JOptionPane.YES_NO_OPTION,
                                              JOptionPane.WARNING_MESSAGE, null, options, options[1]);
    return answer == 0;
  }

  /** Stops Hermes. Called when the window closes or the settings change. */
  public void shutdownClient() {
    AcpClient c = client;
    client = null;
    sessionId = null;
    contextSent = false;
    if (c != null) {
      Thread t = new Thread(c::close, "acp-close");
      t.setDaemon(true);
      t.start();
    }
  }

  /** Stops Hermes and waits for it (the editor window is closing). */
  public void closeAssistant() {
    PANELS.remove(this);
    if (busy) {
      historyDirty |= history.answerEnded(MessageFooter.now()); // closing ends the answer
    }
    saveHistory(); // a turn that is still running is saved as far as it got
    AcpClient c = client;
    client = null;
    if (c != null) {
      c.close();
    }
  }

  // ------------------------------------------------------------------ ACP callbacks

  @Override
  public void onSessionUpdate(JsonNode update) {
    if (replaying) {
      return; // the history of a continued session: already on screen
    }
    String kind = update.path("sessionUpdate").asText("");
    switch (kind) {
      case "agent_message_chunk": {
        JsonNode content = update.path("content");
        if ("text".equals(content.path("type").asText())) {
          String text = content.path("text").asText("");
          onEdt(() -> {
            appendAssistant(text);
            if (!text.trim().isEmpty()) {
              modelSends(tr("Answering..."));
            }
          });
        }
        break;
      }
      case "agent_thought_chunk":
        onEdt(() -> modelSends(tr("Thinking...")));
        break;
      case "tool_call": {
        String id = update.path("toolCallId").asText("");
        String toolKind = update.path("kind").asText("");
        List<File> files = new ArrayList<>();
        for (JsonNode loc : update.path("locations")) {
          if (loc.hasNonNull("path")) {
            files.add(new File(loc.get("path").asText()));
          }
        }
        if ("edit".equals(toolKind) || "delete".equals(toolKind) || "move".equals(toolKind)) {
          editToolCalls.put(id, files);
        }
        String line = describeTool(toolKind, update.path("title").asText(""), files);
        toolCallTitles.put(id, line);
        onEdt(() -> {
          appendTool("• " + line);
          toolStarted(id, line);
        });
        break;
      }
      case "tool_call_update": {
        String id = update.path("toolCallId").asText("");
        String status = update.path("status").asText("");
        if ("completed".equals(status) || "failed".equals(status)) {
          onEdt(() -> toolEnded(id));
        }
        if ("completed".equals(status) && editToolCalls.containsKey(id)) {
          // The AI changed a file: show it in the editor right away.
          onEdt(this::reloadSketchFromDisk);
        } else if ("failed".equals(status) && toolCallTitles.containsKey(id)) {
          String text = contentText(update);
          // A denial is already shown as "Denied: ..." by the permission handler.
          if (!text.contains("denied")) {
            String reason = shortenPaths(firstLine(text));
            onEdt(() -> appendTool("  ✗ " + (reason.isEmpty() ? tr("failed") : reason)));
          }
        }
        break;
      }
      default:
        // plan, usage_update, session_info_update, available_commands_update: not shown
    }
  }

  /** The AI may ask for several edits at once: show one dialog at a time. */
  private final Object permissionLock = new Object();

  /** Answers given in the current turn, by request content. */
  private final Map<String, String> answeredThisTurn = new ConcurrentHashMap<>();

  @Override
  public String onPermissionRequest(JsonNode params) {
    synchronized (permissionLock) {
      // The model sometimes sends the very same change twice (parallel tool
      // calls or a retry): give the answer the user already gave.
      JsonNode toolCall = params.path("toolCall");
      String key = toolCall.path("kind").asText() + "\u0000" + toolCall.path("content") + "\u0000"
                   + toolCall.path("rawInput").path("command").asText();
      String previous = answeredThisTurn.get(key);
      if (previous != null) {
        return previous;
      }
      String answer = askPermission(params);
      if (answer != null) {
        answeredThisTurn.put(key, answer);
      }
      return answer;
    }
  }

  private String askPermission(JsonNode params) {
    AtomicReference<String> answer = new AtomicReference<>();
    try {
      SwingUtilities.invokeAndWait(() -> {
        String a;
        askingPermission = true;
        try {
          // no time: this waits for the user, not for the AI
          statusLabel.setText(tr("Waiting for your confirmation..."));
          if (!editor.isActive()) {
            editor.toFront();
          }
          a = AiPermissionDialog.ask(editor, params, editor.getSketch().getFolder());
        } finally {
          askingPermission = false;
        }
        answer.set(a);
        String what = AiPermissionDialog.summary(params);
        boolean allowed = a != null && a.startsWith("allow");
        appendTool("  " + (allowed ? "✓ " + tr("Allowed: ") : "✗ " + tr("Denied: ")) + what);
        if (runningTools.isEmpty()) {
          phase = ""; // counts anew: the time the user took is not the AI's
          modelDoes(tr("Waiting for the model..."));
        } else {
          runningTools.replaceAll((id, t) -> new RunningTool(t.line));
          showActivity();
        }
      });
    } catch (Exception e) {
      return null;
    }
    return answer.get();
  }

  @Override
  public void onExit(int exitCode) {
    onEdt(() -> {
      // client is null after an intentional shutdown, and still alive when an
      // older process (replaced by a restart) is the one that ended.
      if (client == null || client.isAlive()) {
        return;
      }
      client = null;
      sessionId = null;
      contextSent = false;
      appendError(I18n.format(tr("The AI process ended (code {0}). It starts again with the next message."), exitCode));
    });
  }

  // ------------------------------------------------------------------ sketch reload

  /**
   * Shows on-disk changes in the editor: new or removed files become tabs,
   * changed files are reloaded. A tab with unsaved typing is only replaced
   * when the user agrees.
   */
  private void reloadSketchFromDisk() {
    Sketch sketch = editor.getSketch();
    if (sketch == null || editor.getTabs().isEmpty()) {
      return;
    }
    try {
      File current = editor.getCurrentTab().getSketchFile().getFile();
      if (sketch.filesChangedOnDisk()) {
        boolean unsaved = false;
        for (EditorTab tab : editor.getTabs()) {
          unsaved |= tab.isModified();
        }
        if (unsaved && !confirmDiscard()) {
          return;
        }
        sketch.reload();
        editor.createTabs();
        int index = editor.findTabIndex(current);
        if (index > 0) {
          editor.selectTab(index);
        }
        return;
      }
      for (EditorTab tab : editor.getTabs()) {
        SketchFile f = tab.getSketchFile();
        if (f.isModifiedOnDisk()) {
          if (tab.isModified() && !confirmDiscard()) {
            continue;
          }
          tab.reload();
        }
      }
    } catch (IOException e) {
      appendError(tr("Could not reload the sketch: ") + e.getMessage());
    }
  }

  private boolean confirmDiscard() {
    return JOptionPane.showConfirmDialog(editor,
        tr("The AI changed files that you also edited.\nLoad the AI's version? Your unsaved typing will be lost."),
        tr("AI Assistant"), JOptionPane.YES_NO_OPTION, JOptionPane.WARNING_MESSAGE) == JOptionPane.YES_OPTION;
  }

  // ------------------------------------------------------------------ transcript

  private static String describeTool(String kind, String title, List<File> files) {
    String name = files.isEmpty() ? "" : files.get(0).getName();
    switch (kind) {
      case "read":
        return name.isEmpty() ? title : tr("Read ") + name;
      case "edit":
        return name.isEmpty() ? title : tr("Edit ") + name;
      case "delete":
        return name.isEmpty() ? title : tr("Delete ") + name;
      case "search":
        return tr("Search: ") + stripToolName(title);
      case "execute":
        return tr("Run: ") + stripToolName(title);
      default:
        return title;
    }
  }

  /** "terminal: ls -la" to "ls -la". */
  private static String stripToolName(String title) {
    int i = title.indexOf(": ");
    return i > 0 && i < 30 ? title.substring(i + 2) : title;
  }

  private static String contentText(JsonNode update) {
    StringBuilder sb = new StringBuilder();
    for (JsonNode c : update.path("content")) {
      if (c.path("content").has("text")) {
        sb.append(c.path("content").path("text").asText());
      }
    }
    return sb.toString();
  }

  private static final java.util.regex.Pattern WINDOWS_PATH =
      java.util.regex.Pattern.compile("[A-Za-z]:[\\\\/](?:[^\\\\/\\s`'\"]+[\\\\/])*([^\\\\/\\s`'\":]+)");

  /** "C:\Users\...\Blink\Blink.ino" to "Blink.ino", so messages stay readable. */
  static String shortenPaths(String s) {
    return WINDOWS_PATH.matcher(s).replaceAll("$1");
  }

  private static String firstLine(String s) {
    String t = s.trim();
    int nl = t.indexOf('\n');
    if (nl >= 0) {
      t = t.substring(0, nl);
    }
    return t.length() > 160 ? t.substring(0, 160) + "..." : t;
  }

  /** Your message and when it was sent (null: saved without a time). */
  private void appendUser(String text, String time) {
    chatView.addUser(text, time);
    lastWasAssistantText = false;
    record(ChatHistory.USER, text, time);
  }

  /** The line under your message saying what was sent with it. */
  private void appendAttachment(String note) {
    chatView.addAttachment(note);
    record(ChatHistory.ATTACH, note);
  }

  private void appendAssistant(String text) {
    boolean newBlock = !lastWasAssistantText;
    if (newBlock) {
      // a new block of AI text: drop the blank lines the model starts with
      text = text.replaceFirst("^\\s+", "");
      if (text.isEmpty()) {
        return;
      }
    }
    chatView.appendAi(text, newBlock);
    lastWasAssistantText = true;
    if (newBlock) {
      record(ChatHistory.AI, text);
    } else if (recording && !history.entries.isEmpty()) {
      // the AI's text arrives in pieces: one entry per block
      history.entries.get(history.entries.size() - 1).text += text;
      historyDirty = true;
    }
  }

  private void appendTool(String text) {
    chatView.addTool(text);
    lastWasAssistantText = false;
    record(ChatHistory.TOOL, text);
  }

  private void appendInfo(String text) {
    chatView.addNote(text, false);
    lastWasAssistantText = false;
    record(ChatHistory.INFO, text);
  }

  /** An info line that is not kept in the saved conversation; returned so it can be taken away. */
  private Component appendNotice(String text) {
    Component note = chatView.addNote(text, false);
    lastWasAssistantText = false;
    return note;
  }

  private void appendError(String text) {
    chatView.addNote(text, true);
    lastWasAssistantText = false;
    record(ChatHistory.ERROR, text);
  }

  private void record(String type, String text) {
    record(type, text, null);
  }

  private void record(String type, String text, String time) {
    if (recording) {
      history.entries.add(new ChatHistory.Entry(type, text, time));
      historyDirty = true;
    }
  }

  /** Draws the conversation kept in {@link #history} (after opening, or after old messages were dropped). */
  private void showHistory(String headline) {
    recording = false;
    try {
      chatView.clear();
      lastWasAssistantText = false;
      if (headline != null) {
        appendInfo(headline);
      }
      if (history.omitted > 0) {
        appendInfo(I18n.format(tr("{0} earlier messages are not shown."), history.omitted));
      }
      for (ChatHistory.Entry e : history.entries) {
        switch (e.type) {
          case ChatHistory.USER:
            appendUser(e.text, e.time);
            break;
          case ChatHistory.ATTACH:
            appendAttachment(e.text);
            break;
          case ChatHistory.AI:
            lastWasAssistantText = false; // each entry is a block of its own
            appendAssistant(e.text);
            showAnswerTime(e);
            break;
          case ChatHistory.TOOL:
            appendTool(e.text);
            showAnswerTime(e);
            break;
          case ChatHistory.ERROR:
            appendError(e.text);
            break;
          default:
            appendInfo(e.text);
        }
      }
      lastWasAssistantText = false;
      chatView.answerDone();
    } finally {
      recording = true;
    }
  }

  /** The saved time of an answer: on its last text or tool line. */
  private void showAnswerTime(ChatHistory.Entry e) {
    if (e.time != null) {
      chatView.setAnswerTime(e.time);
    }
  }

  // ------------------------------------------------------------------ code blocks

  /**
   * The tab a code block's Diff or Apply is for: with one tab that one at
   * once, with more a menu under the button (right-aligned), the current tab
   * first and then the others in their order. A tab that cannot be changed
   * (e.g. "use external editor") is grayed out.
   */
  private void chooseTab(JComponent button, java.util.function.Consumer<EditorTab> then) {
    List<EditorTab> tabs = editor.getTabs();
    if (tabs.isEmpty()) {
      return;
    }
    if (tabs.size() == 1) {
      then.accept(tabs.get(0));
      return;
    }
    List<EditorTab> order = new ArrayList<>(tabs);
    EditorTab current = editor.getCurrentTab();
    if (order.remove(current)) {
      order.add(0, current);
    }
    javax.swing.JPopupMenu menu = new javax.swing.JPopupMenu();
    for (EditorTab tab : order) {
      javax.swing.JMenuItem item = new javax.swing.JMenuItem(tab.getSketchFile().getFileName());
      item.setEnabled(tab.getTextArea().isEditable());
      item.addActionListener(e -> then.accept(tab));
      menu.add(item);
    }
    menu.show(button, button.getWidth() - menu.getPreferredSize().width, button.getHeight());
  }

  /** The code as it goes into a tab: ending with a line break, like a file. */
  private static String asTabText(String code) {
    return code.endsWith("\n") ? code : code + "\n";
  }

  /** Diff of a code block: a window with how it differs from the chosen tab. */
  private void diffCode(String code, JComponent button) {
    chooseTab(button, tab -> {
      Runnable apply = tab.getTextArea().isEditable() ? () -> applyCode(tab, code) : null;
      new CodeDiffDialog(SwingUtilities.getWindowAncestor(this), tab.getSketchFile().getFileName(), tab.getText(),
                         asTabText(code), apply).setVisible(true);
    });
  }

  /** Apply of a code block: it replaces all of the chosen tab (one step for Undo), and that tab is shown. */
  private void applyCode(String code, JComponent button) {
    chooseTab(button, tab -> applyCode(tab, code));
  }

  private void applyCode(EditorTab tab, String code) {
    int index = editor.getTabs().indexOf(tab);
    if (index < 0 || !tab.getTextArea().isEditable()) {
      java.awt.Toolkit.getDefaultToolkit().beep(); // closed meanwhile, or "use external editor"
      return;
    }
    if (editor.getCurrentTab() != tab) {
      editor.selectTab(index);
    }
    String text = asTabText(code);
    if (!text.equals(tab.getText())) {
      tab.setText(text);
      tab.getTextArea().setCaretPosition(0);
    }
    tab.getTextArea().requestFocusInWindow();
  }

  /** A code block in the editor's syntax colors, Arduino code with the editor's keywords. */
  private void prepareCodeArea(org.fife.ui.rsyntaxtextarea.RSyntaxTextArea area, boolean arduino) {
    java.io.InputStream in = null;
    try {
      in = Theme.getThemeResource("theme/syntax/" + PreferencesData.get("editor.syntax_theme", "default") + ".xml")
          .getInputStream();
      org.fife.ui.rsyntaxtextarea.Theme.load(in).apply(area);
    } catch (Exception e) {
      // RSyntaxTextArea's own colors
    } finally {
      if (in != null) {
        try {
          in.close();
        } catch (IOException e) {
          // nothing to do
        }
      }
    }
    applyEditorStyles(area);
    if (arduino && base != null) {
      ((org.fife.ui.rsyntaxtextarea.RSyntaxDocument) area.getDocument())
          .setTokenMakerFactory(new processing.app.syntax.ArduinoTokenMakerFactory(base.getPdeKeywords()));
    }
  }

  /** Token types of code and the editor.*.style of theme.txt that colors them, as the editor uses them. */
  private static final Object[][] EDITOR_STYLES = {
      {org.fife.ui.rsyntaxtextarea.TokenTypes.DATA_TYPE, "data_type"},
      {org.fife.ui.rsyntaxtextarea.TokenTypes.FUNCTION, "function"},
      {org.fife.ui.rsyntaxtextarea.TokenTypes.RESERVED_WORD, "reserved_word"},
      {org.fife.ui.rsyntaxtextarea.TokenTypes.RESERVED_WORD_2, "reserved_word_2"},
      {org.fife.ui.rsyntaxtextarea.TokenTypes.VARIABLE, "variable"},
      {org.fife.ui.rsyntaxtextarea.TokenTypes.OPERATOR, "operator"},
      {org.fife.ui.rsyntaxtextarea.TokenTypes.COMMENT_DOCUMENTATION, "comment1"},
      {org.fife.ui.rsyntaxtextarea.TokenTypes.COMMENT_EOL, "comment1"},
      {org.fife.ui.rsyntaxtextarea.TokenTypes.COMMENT_KEYWORD, "comment1"},
      {org.fife.ui.rsyntaxtextarea.TokenTypes.COMMENT_MARKUP, "comment1"},
      {org.fife.ui.rsyntaxtextarea.TokenTypes.COMMENT_MULTILINE, "comment2"},
      {org.fife.ui.rsyntaxtextarea.TokenTypes.LITERAL_BOOLEAN, "literal_boolean"},
      {org.fife.ui.rsyntaxtextarea.TokenTypes.LITERAL_CHAR, "literal_char"},
      {org.fife.ui.rsyntaxtextarea.TokenTypes.LITERAL_STRING_DOUBLE_QUOTE, "literal_string_double_quote"},
      {org.fife.ui.rsyntaxtextarea.TokenTypes.PREPROCESSOR, "preprocessor"},
  };

  /**
   * The colors of theme.txt over the syntax theme's, as the editor does
   * (SketchTextArea): a theme without a syntax theme of its own (Dark) still
   * gets its own colors in code blocks, not the default theme's dark text.
   */
  private static void applyEditorStyles(org.fife.ui.rsyntaxtextarea.RSyntaxTextArea area) {
    org.fife.ui.rsyntaxtextarea.SyntaxScheme scheme = area.getSyntaxScheme();
    for (Object[] entry : EDITOR_STYLES) {
      int type = (Integer) entry[0];
      try {
        if (Theme.get("editor." + entry[1] + ".style") == null) {
          continue;
        }
        Map<String, Object> styled = Theme.getStyledFont((String) entry[1], area.getFont());
        org.fife.ui.rsyntaxtextarea.Style style = scheme.getStyle(type);
        style.foreground = (Color) styled.get("color");
        style.font = (Font) styled.get("font");
        scheme.setStyle(type, style);
      } catch (RuntimeException e) {
        // a style theme.txt has wrong: the syntax theme's color stays
      }
    }
    try {
      Color text = Theme.getColor("editor.fgcolor");
      if (text != null) {
        org.fife.ui.rsyntaxtextarea.Style style = scheme.getStyle(org.fife.ui.rsyntaxtextarea.TokenTypes.IDENTIFIER);
        style.foreground = text;
        scheme.setStyle(org.fife.ui.rsyntaxtextarea.TokenTypes.IDENTIFIER, style);
        area.setForeground(text);
      }
    } catch (RuntimeException e) {
      // the syntax theme's text color stays
    }
  }

  private static void onEdt(Runnable r) {
    if (SwingUtilities.isEventDispatchThread()) {
      r.run();
    } else {
      SwingUtilities.invokeLater(r);
    }
  }
}
