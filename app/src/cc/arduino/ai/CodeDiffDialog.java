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
import java.awt.Dimension;
import java.awt.FlowLayout;
import java.awt.Font;
import java.awt.Window;

import javax.swing.BorderFactory;
import javax.swing.Box;
import javax.swing.BoxLayout;
import javax.swing.JButton;
import javax.swing.JComponent;
import javax.swing.JDialog;
import javax.swing.JLabel;
import javax.swing.JPanel;
import javax.swing.JScrollPane;

import processing.app.Base;
import processing.app.I18n;
import processing.app.Theme;

/**
 * The Diff of a code block: how the code differs from a tab of the sketch
 * (the tab's lines it removes in red, the lines it adds in green), with
 * "Apply to (tab)" and Close. The window does not block the IDE.
 */
final class CodeDiffDialog extends JDialog {

  /**
   * @param tabName the tab's file name, e.g. "A.cpp"
   * @param apply   replaces the tab with the code; null when the tab cannot be changed
   */
  CodeDiffDialog(Window owner, String tabName, String tabText, String code, Runnable apply) {
    super(owner, I18n.format(tr("Differences from {0}"), tabName), ModalityType.MODELESS);
    JPanel root = new JPanel(new BorderLayout(0, Theme.scale(8)));
    root.setBorder(BorderFactory.createEmptyBorder(Theme.scale(10), Theme.scale(12), Theme.scale(10), Theme.scale(12)));
    JPanel header = new JPanel();
    header.setLayout(new BoxLayout(header, BoxLayout.Y_AXIS));
    root.add(header, BorderLayout.NORTH);

    boolean same = tabText.equals(code);
    JComponent body;
    if (same) {
      JLabel l = new JLabel(I18n.format(tr("No differences: {0} already has this code."), tabName));
      l.setFont(l.getFont().deriveFont(Font.BOLD));
      header.add(l);
      body = null;
    } else {
      DiffView view = new DiffView(tabText, code);
      JLabel l = new JLabel(tabName + "   (+" + view.getAddedCount() + " / -" + view.getRemovedCount() + ")");
      l.setFont(l.getFont().deriveFont(Font.BOLD));
      header.add(l);
      header.add(Box.createVerticalStrut(Theme.scale(2)));
      header.add(new JLabel(tr("Red: lines of the tab that the code removes. Green: lines that the code adds.")));
      JScrollPane scroll = new JScrollPane(view);
      scroll.getViewport().setBackground(AiTheme.diffBg());
      int lineHeight = view.getFontMetrics(view.getFont()).getHeight();
      // as tall as the diff, within limits
      int height = Math.max(Theme.scale(120), Math.min(Theme.scale(480), (view.getLineCount() + 2) * lineHeight + Theme.scale(30)));
      scroll.setPreferredSize(new Dimension(Theme.scale(760), height));
      body = scroll;
    }
    if (body != null) {
      root.add(body, BorderLayout.CENTER);
    }

    JPanel buttons = new JPanel(new FlowLayout(FlowLayout.RIGHT, Theme.scale(6), 0));
    if (!same) {
      JButton applyButton = new JButton(I18n.format(tr("Apply to {0}"), tabName));
      applyButton.setEnabled(apply != null);
      applyButton.addActionListener(e -> {
        dispose();
        apply.run();
      });
      buttons.add(applyButton);
    }
    JButton close = new JButton(tr("Close"));
    close.addActionListener(e -> dispose());
    buttons.add(close);
    root.add(buttons, BorderLayout.SOUTH);
    setContentPane(root);
    getRootPane().setDefaultButton(close);
    setDefaultCloseOperation(DISPOSE_ON_CLOSE);
    Base.registerWindowCloseKeys(getRootPane(), e -> dispose());
    pack();
    setLocationRelativeTo(owner);
  }
}
