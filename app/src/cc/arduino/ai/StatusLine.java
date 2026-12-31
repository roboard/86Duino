/*
 * This file is part of 86Duino IDE.
 *
 * 86Duino IDE is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

package cc.arduino.ai;

import java.awt.Dimension;
import java.awt.FontMetrics;
import java.awt.Graphics;
import java.awt.Graphics2D;
import java.awt.Insets;
import java.awt.RenderingHints;
import java.awt.Toolkit;
import java.awt.event.MouseEvent;
import java.text.BreakIterator;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.function.IntSupplier;

import javax.swing.BorderFactory;
import javax.swing.JComponent;
import javax.swing.JLabel;
import javax.swing.Timer;
import javax.swing.ToolTipManager;

import processing.app.I18n;
import processing.app.Theme;

import static processing.app.I18n.tr;

/**
 * The status line under the title bar ("Thinking...", "Reading xxx"): as tall
 * as the editor's row of tabs beside it, the text centered, on two lines when
 * it is long; longer text ends in "…" and shows whole as a tooltip. While
 * something runs, how long it has taken so far is counted behind the text.
 */
final class StatusLine extends JComponent {

  private static final int MAX_LINES = 2;
  private static final String ELLIPSIS = "…";
  /** The time is shown from this many seconds on: short steps would only make it flicker. */
  private static final int COUNT_FROM = 3;

  private String text = "";
  /** What the text says began at this System.nanoTime(), or null: no time is shown. */
  private Long since;
  /** The time as it was last drawn, with its brackets ("" for none). */
  private String count = "";
  /** Looks at the clock while there is a time to count. */
  private final Timer clock = new Timer(200, e -> tick());
  /** How tall the editor's row of tabs is (0: not known). */
  private IntSupplier rowHeight = () -> 0;
  /** The text did not fit when it was last drawn: the tooltip shows all of it. */
  private boolean cut;

  StatusLine() {
    setOpaque(true);
    setFont(AiTheme.inPanelFont(new JLabel().getFont()));
    setBorder(BorderFactory.createEmptyBorder(0, Theme.scale(10), 0, Theme.scale(10)));
    ToolTipManager.sharedInstance().registerComponent(this);
  }

  void setRowHeight(IntSupplier rowHeight) {
    this.rowHeight = rowHeight;
    revalidate();
  }

  /** A text without a time. */
  void setText(String text) {
    show(text, null);
  }

  /** A text for something that runs since this System.nanoTime(): the time is counted behind it. */
  void setText(String text, long since) {
    show(text, since);
  }

  private void show(String text, Long since) {
    text = text == null ? "" : text.trim();
    if (!text.equals(this.text)) {
      this.text = text;
      repaint();
    }
    this.since = since;
    tick();
    runClock();
  }

  private void tick() {
    String now = countText();
    if (!now.equals(count)) {
      count = now;
      repaint();
    }
  }

  private String countText() {
    long s = since == null ? 0 : (System.nanoTime() - since) / 1000000000L;
    return s < COUNT_FROM ? "" : I18n.format(tr("{0} ({1})"), "", MessageFooter.duration(s, "%02d"));
  }

  /** The clock only runs in a window: a closed one must not be kept alive by it. */
  private void runClock() {
    if (since != null && isDisplayable()) {
      clock.start();
    } else {
      clock.stop();
    }
  }

  @Override
  public void addNotify() {
    super.addNotify();
    tick();
    runClock();
  }

  @Override
  public void removeNotify() {
    super.removeNotify();
    runClock();
  }

  String getText() {
    return text;
  }

  @Override
  public Dimension getPreferredSize() {
    Insets in = getInsets();
    int line = lineHeight(getFontMetrics(getFont())) + in.top + in.bottom;
    int row = rowHeight.getAsInt();
    return new Dimension(0, Math.max(line, row > 0 ? row : Theme.scale(33)));
  }

  @Override
  public String getToolTipText(MouseEvent e) {
    return cut ? text : null;
  }

  @Override
  protected void paintComponent(Graphics g0) {
    Graphics2D g = (Graphics2D) g0.create();
    g.setColor(getBackground());
    g.fillRect(0, 0, getWidth(), getHeight());
    Map<?, ?> hints = (Map<?, ?>) Toolkit.getDefaultToolkit().getDesktopProperty("awt.font.desktophints");
    if (hints != null) {
      g.addRenderingHints(hints);
    } else {
      g.setRenderingHint(RenderingHints.KEY_TEXT_ANTIALIASING, RenderingHints.VALUE_TEXT_ANTIALIAS_ON);
    }
    g.setFont(getFont());
    g.setColor(getForeground());
    FontMetrics fm = g.getFontMetrics();
    Insets in = getInsets();
    int width = getWidth() - in.left - in.right;
    int room = getHeight() - in.top - in.bottom;
    int step = lineHeight(fm);
    int max = Math.max(1, Math.min(MAX_LINES, room / step));
    List<String> lines = wrap(text, fm, Math.max(1, width));
    cut = lines.size() > max;
    if (cut) {
      lines = new ArrayList<>(lines.subList(0, max));
    }
    // the time goes behind the last line, or on a line of its own; the text gives way to it
    int last = lines.size() - 1;
    if (!cut && fm.stringWidth(lines.get(last) + count) <= width) {
      lines.set(last, lines.get(last) + count);
    } else if (!cut && lines.size() < max) {
      lines.add(count.trim());
    } else {
      cut = true;
      lines.set(last, ellipsize(lines.get(last), fm, width - fm.stringWidth(count)) + count);
    }
    int y = in.top + (room - lines.size() * step) / 2 + fm.getAscent();
    for (String line : lines) {
      g.drawString(line, in.left + (width - fm.stringWidth(line)) / 2, y);
      y += step;
    }
    g.dispose();
  }

  /**
   * Lines close together (no leading), so two fit in the row of tabs' height
   * even at 100%.
   */
  private static int lineHeight(FontMetrics fm) {
    return fm.getAscent() + fm.getDescent();
  }

  /** The line with "…" at its end, cut so both fit. */
  private static String ellipsize(String line, FontMetrics fm, int width) {
    String s = line;
    while (!s.isEmpty() && fm.stringWidth(s + ELLIPSIS) > width) {
      s = s.substring(0, s.length() - 1);
    }
    return s.replaceAll("\\s+$", "") + ELLIPSIS;
  }

  /**
   * The text in lines no wider than width: broken between words, or between
   * any two Chinese characters; a word longer than a line is cut anywhere.
   */
  static List<String> wrap(String text, FontMetrics fm, int width) {
    List<String> lines = new ArrayList<>();
    for (String para : text.split("\r?\n")) {
      BreakIterator it = BreakIterator.getLineInstance();
      it.setText(para);
      int start = 0;
      int fit = 0; // end of the longest piece from start that fits
      int end = it.next();
      while (end != BreakIterator.DONE) {
        if (fm.stringWidth(para.substring(start, end).replaceAll("\\s+$", "")) <= width) {
          fit = end;
          end = it.next();
        } else if (fit > start) {
          lines.add(para.substring(start, fit).replaceAll("\\s+$", ""));
          start = fit;
        } else {
          // one word wider than the line
          int cutAt = start + 1;
          while (cutAt < end && fm.stringWidth(para.substring(start, cutAt + 1)) <= width) {
            cutAt++;
          }
          lines.add(para.substring(start, cutAt));
          start = cutAt;
          fit = start;
        }
      }
      String rest = para.substring(start).replaceAll("\\s+$", "");
      if (!rest.isEmpty() || lines.isEmpty()) {
        lines.add(rest);
      }
    }
    return lines;
  }
}
