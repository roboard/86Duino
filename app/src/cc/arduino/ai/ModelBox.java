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
import java.awt.event.KeyAdapter;
import java.awt.event.KeyEvent;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Locale;

import javax.accessibility.Accessible;
import javax.swing.AbstractListModel;
import javax.swing.ComboBoxEditor;
import javax.swing.ComboBoxModel;
import javax.swing.JComboBox;
import javax.swing.JList;
import javax.swing.SwingUtilities;
import javax.swing.event.DocumentEvent;
import javax.swing.event.DocumentListener;
import javax.swing.event.PopupMenuEvent;
import javax.swing.event.PopupMenuListener;
import javax.swing.plaf.basic.ComboPopup;
import javax.swing.text.JTextComponent;

import processing.app.Theme;

/**
 * The model box of Preferences &gt; AI: all models of the provider in the list
 * that drops down, and typing shows only the ones with that text ("qwen 35b":
 * with both words). Enter takes the marked one. A name that is not in the list
 * can be typed too. The arrow always shows the whole list.
 */
final class ModelBox extends JComboBox<String> {

  /** Rows shown at once; more scroll. */
  static final int ROWS = 10;

  /** The models shown in the list, and the chosen one (it need not be one of them). */
  private static final class Shown extends AbstractListModel<String> implements ComboBoxModel<String> {
    private List<String> models = Collections.emptyList();
    private Object selected;

    void show(List<String> list) {
      int size = Math.max(models.size(), list.size());
      models = list;
      fireContentsChanged(this, 0, Math.max(0, size - 1));
    }

    @Override
    public int getSize() {
      return models.size();
    }

    @Override
    public String getElementAt(int i) {
      return i >= 0 && i < models.size() ? models.get(i) : null;
    }

    @Override
    public void setSelectedItem(Object item) {
      selected = item;
      fireContentsChanged(this, -1, -1);
    }

    @Override
    public Object getSelectedItem() {
      return selected;
    }
  }

  private final Shown shown;
  /** All models of the provider. */
  private List<String> all = Collections.emptyList();
  /** The list changes, not the choice: what was typed stays. */
  private boolean keepText;
  /** The box itself writes its text (a model was chosen): nothing to filter. */
  private boolean writing;
  /** The list that dropped down holds only the matching models. */
  private boolean filtering;
  /** The list is closed and opened again only to fit its rows. */
  private boolean resizing;
  /** The text changed; looked at once after the event (setText is a remove and an insert). */
  private boolean pending;
  private boolean typed;
  private Runnable textChanged = () -> {
  };

  ModelBox() {
    super(new Shown());
    shown = (Shown) getModel();
    setEditable(true);
    setMaximumRowCount(ROWS);
    JTextComponent text = text();
    text.getDocument().addDocumentListener(new DocumentListener() {
      @Override
      public void insertUpdate(DocumentEvent e) {
        changed();
      }

      @Override
      public void removeUpdate(DocumentEvent e) {
        changed();
      }

      @Override
      public void changedUpdate(DocumentEvent e) {
      }
    });
    text.addKeyListener(new KeyAdapter() {
      @Override
      public void keyPressed(KeyEvent e) {
        if (e.getKeyCode() == KeyEvent.VK_ENTER && filtering && isPopupVisible()) {
          String marked = popupList() == null ? null : (String) popupList().getSelectedValue();
          if (marked != null) {
            choose(marked);
          }
          hidePopup();
          e.consume(); // not the dialog's OK
        }
      }
    });
    addPopupMenuListener(new PopupMenuListener() {
      @Override
      public void popupMenuWillBecomeVisible(PopupMenuEvent e) {
        if (!filtering) {
          show(all); // opened with the arrow
        }
      }

      @Override
      public void popupMenuWillBecomeInvisible(PopupMenuEvent e) {
        if (!resizing) {
          filtering = false;
        }
      }

      @Override
      public void popupMenuCanceled(PopupMenuEvent e) {
      }
    });
  }

  /** Called when the text has changed, typed or chosen. */
  void onTextChanged(Runnable action) {
    textChanged = action;
  }

  /** The models to choose from; the text stays. */
  void setModels(List<String> models) {
    all = new ArrayList<>(models);
    if (isPopupVisible()) {
      hidePopup();
    }
    show(all);
  }

  /** The listed models, empty while there is no list. */
  List<String> models() {
    return all;
  }

  /** Shows this model, one of the list or not. */
  void choose(String model) {
    setSelectedItem(model);
    // also when it was chosen already and something else was typed since
    configureEditor(getEditor(), model);
  }

  /** The model in the box, as typed or chosen. */
  String model() {
    return text().getText().trim();
  }

  /** The models with every word of the text in their name. */
  List<String> matches(String text) {
    String[] words = text.toLowerCase(Locale.ROOT).trim().split("\\s+");
    List<String> found = new ArrayList<>();
    for (String m : all) {
      String name = m.toLowerCase(Locale.ROOT);
      boolean match = true;
      for (String w : words) {
        match &= name.contains(w);
      }
      if (match) {
        found.add(m);
      }
    }
    return found;
  }

  private JTextComponent text() {
    return (JTextComponent) getEditor().getEditorComponent();
  }

  /** The list that drops down. */
  private JList<?> popupList() {
    Accessible popup = getUI().getAccessibleChild(this, 0);
    return popup instanceof ComboPopup ? ((ComboPopup) popup).getList() : null;
  }

  private void show(List<String> models) {
    keepText = true;
    try {
      shown.show(models);
    } finally {
      keepText = false;
    }
  }

  @Override
  public void configureEditor(ComboBoxEditor editor, Object item) {
    if (keepText) {
      return; // the look and feel would put the chosen model back over what is typed
    }
    writing = true;
    try {
      super.configureEditor(editor, item);
    } finally {
      writing = false;
    }
  }

  private void changed() {
    typed = !writing;
    if (pending) {
      return;
    }
    pending = true;
    SwingUtilities.invokeLater(() -> {
      pending = false;
      if (typed) {
        filter();
      }
      textChanged.run();
    });
  }

  /** Drops down the models with the typed text (all of them for an empty box). */
  private void filter() {
    if (all.isEmpty() || !text().isFocusOwner()) {
      return;
    }
    String text = model();
    List<String> found = matches(text);
    boolean done = found.isEmpty() || (found.size() == 1 && found.get(0).equals(text));
    int rows = Math.min(ROWS, shown.getSize());
    filtering = !done;
    show(done ? all : found);
    if (done) {
      hidePopup();
      return;
    }
    if (isPopupVisible() && rows != Math.min(ROWS, found.size())) {
      resizing = true;
      try {
        hidePopup();
      } finally {
        resizing = false;
      }
    }
    if (!isPopupVisible()) {
      showPopup();
    }
    JList<?> list = popupList();
    if (list != null) {
      // Enter takes the exact name, or the first one
      list.setSelectedIndex(Math.max(0, found.indexOf(text)));
      list.ensureIndexIsVisible(list.getSelectedIndex());
    }
  }

  /** Not as wide as the longest name: that would make the whole page wider than the dialog. */
  @Override
  public Dimension getPreferredSize() {
    Dimension d = super.getPreferredSize();
    return new Dimension(Math.min(d.width, Theme.scale(200)), d.height);
  }

  @Override
  public Dimension getMinimumSize() {
    Dimension d = super.getMinimumSize();
    return new Dimension(Math.min(d.width, Theme.scale(200)), d.height);
  }
}
