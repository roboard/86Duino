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

import java.awt.Dimension;
import java.awt.Font;
import java.awt.Graphics;
import java.awt.Graphics2D;
import java.awt.RenderingHints;
import java.awt.Toolkit;
import java.awt.font.FontRenderContext;
import java.awt.geom.Rectangle2D;
import java.time.DateTimeException;
import java.time.Duration;
import java.time.LocalDate;
import java.time.LocalDateTime;
import java.time.format.DateTimeFormatter;
import java.util.Map;

import javax.swing.Box;
import javax.swing.BoxLayout;
import javax.swing.JComponent;
import javax.swing.JPanel;

import processing.app.I18n;
import processing.app.Theme;

/**
 * The line under a message: its copy icon and its time, the icon on the outer
 * side (left for the AI, right for you). As tall as the icon alone. Either can
 * be missing: a message saved without a time, an answer without text to copy.
 */
final class MessageFooter extends JPanel {

  private static final DateTimeFormatter FULL = DateTimeFormatter.ofPattern("uuuu-MM-dd HH:mm:ss");
  private static final DateTimeFormatter THIS_YEAR = DateTimeFormatter.ofPattern("MM-dd HH:mm:ss");
  private static final DateTimeFormatter TODAY = DateTimeFormatter.ofPattern("HH:mm:ss");

  private final TimeText time;

  /**
   * @param copy  the copy icon, or null
   * @param time  when the message was sent or the answer ended, or null
   * @param since when the question of the answer was sent (its tooltip tells how long it took), or null
   */
  MessageFooter(CopyButton copy, LocalDateTime time, LocalDateTime since, boolean right) {
    setLayout(new BoxLayout(this, BoxLayout.X_AXIS));
    setOpaque(false);
    setBackground(AiTheme.chatBg()); // the copy icon draws its front sheet with it
    this.time = time == null ? null : new TimeText(time, tooltip(time, since));
    // the icon has some space around it, which counts for the 8 pixels between them
    int gap = copy == null ? CopyButton.pad() : Theme.scale(8) - CopyButton.pad();
    if (right) {
      if (this.time != null) {
        add(this.time);
        add(Box.createHorizontalStrut(gap));
      }
      if (copy != null) {
        add(copy);
      }
    } else {
      if (copy != null) {
        add(copy);
      }
      if (this.time != null) {
        add(Box.createHorizontalStrut(gap));
        add(this.time);
      }
    }
  }

  /** A new day has begun: yesterday's times get their date. */
  void dayChanged() {
    if (time != null) {
      time.revalidate();
      time.repaint();
    }
  }

  // ------------------------------------------------------------------ times

  /** The time now, as it is saved with a message. */
  static String now() {
    return FULL.format(LocalDateTime.now());
  }

  /** A saved time; null when there is none or it is mistyped. */
  static LocalDateTime parse(String saved) {
    if (saved == null) {
      return null;
    }
    try {
      return LocalDateTime.parse(saved, FULL);
    } catch (DateTimeException e) {
      return null;
    }
  }

  /** Only the time for today, with the date for another day of this year, with the year for another year. */
  static String shortText(LocalDateTime time, LocalDate today) {
    if (time.toLocalDate().equals(today)) {
      return TODAY.format(time);
    }
    return (time.getYear() == today.getYear() ? THIS_YEAR : FULL).format(time);
  }

  /** The full time and, for an answer, how long it took. */
  static String tooltip(LocalDateTime time, LocalDateTime since) {
    String full = FULL.format(time);
    if (since == null || time.isBefore(since)) { // before: the computer's clock was changed
      return full;
    }
    return I18n.format(tr("{0} (took {1})"), full, duration(Duration.between(since, time).getSeconds(), "%d"));
  }

  /**
   * "1 h 2 min 3 s", "2 min 3 s" or "3 s".
   *
   * @param small the format of the minutes and seconds after a larger unit: "%d", or "%02d" for a running count
   */
  static String duration(long s, String small) {
    // as text: numbers would get thousands separators
    if (s >= 3600) {
      return I18n.format(tr("{0} h {1} min {2} s"), "" + s / 3600, String.format(small, s / 60 % 60), String.format(small, s % 60));
    }
    if (s >= 60) {
      return I18n.format(tr("{0} min {1} s"), "" + s / 60, String.format(small, s % 60));
    }
    return I18n.format(tr("{0} s"), "" + s);
  }

  /**
   * The time, with digits as tall as the copy icon's drawing (so it follows
   * the conversation's small font like the icon does, and the line does not
   * get taller).
   */
  private static final class TimeText extends JComponent {
    private final LocalDateTime time;

    TimeText(LocalDateTime time, String tooltip) {
      this.time = time;
      setOpaque(false);
      setForeground(AiTheme.timeFg());
      setToolTipText(tooltip);
    }

    private String text() {
      return shortText(time, LocalDate.now());
    }

    /** Where a digit is drawn, from the baseline (a font's digits can reach below it). */
    private static Rectangle2D digit(Font f) {
      return f.createGlyphVector(new FontRenderContext(null, true, true), "0").getVisualBounds();
    }

    /** The small font, resized until its digits have the icon's height. */
    private Font digitFont() {
      Font f = getFont();
      double height = digit(f).getHeight();
      return height <= 0 ? f : f.deriveFont((float) (f.getSize2D() * CopyButton.glyph(f) / height));
    }

    @Override
    public Dimension getPreferredSize() {
      if (getFont() == null) {
        return new Dimension(0, 0);
      }
      return new Dimension(getFontMetrics(digitFont()).stringWidth(text()) + 1,
                           CopyButton.glyph(getFont()) + 2 * CopyButton.pad());
    }

    @Override
    public Dimension getMinimumSize() {
      return getPreferredSize();
    }

    @Override
    public Dimension getMaximumSize() {
      return getPreferredSize();
    }

    @Override
    protected void paintComponent(Graphics g) {
      Graphics2D g2 = (Graphics2D) g.create();
      try {
        // smooth text as the system has it set, like the labels
        Object hints = Toolkit.getDefaultToolkit().getDesktopProperty("awt.font.desktophints");
        if (hints instanceof Map) {
          g2.addRenderingHints((Map<?, ?>) hints);
        } else {
          g2.setRenderingHint(RenderingHints.KEY_TEXT_ANTIALIASING, RenderingHints.VALUE_TEXT_ANTIALIAS_ON);
        }
        Font font = digitFont();
        g2.setFont(font);
        g2.setColor(getForeground());
        // the digits' middle on the line's middle, where the icon's is
        g2.drawString(text(), 0, (int) Math.round(getHeight() / 2.0 - digit(font).getCenterY()));
      } finally {
        g2.dispose();
      }
    }
  }
}
