#pragma once
#include "DesktopColors.h"

// Scope form rules to dialogs so charts, text delegates and the overview retain
// their own drawing. Native file pickers and title bars remain system-owned.
inline QString desktopDialogSheet(bool dark) {
    return DesktopColors{dark}.apply(QStringLiteral(R"QSS(
QDialog, QMessageBox, QInputDialog, QProgressDialog, QWizard, QWizardPage {
    color:@fg; background-color:@bg;
}
QDialog QLabel, QDialog QCheckBox, QDialog QRadioButton {
    color:@fg; background:transparent; border:0;
}
QDialog QLabel:disabled, QDialog QCheckBox:disabled, QDialog QRadioButton:disabled {
    color:@off;
}
QDialog QLabel#testHeading {font-size:18px; font-weight:600; color:@fg;}
QDialog QLabel#testDescription, QDialog QLabel#otpEmpty {color:@soft;}
QDialog QFrame#testSteps {background:@panel; border:1px solid @edge; border-radius:12px;}
QDialog QCheckBox, QDialog QRadioButton {spacing:6px; padding:1px 0;}
QDialog QCheckBox::indicator, QDialog QGroupBox::indicator {
    width:14px; height:14px; background:@field; border:1px solid @soft; border-radius:4px;
}
QDialog QCheckBox::indicator:checked, QDialog QGroupBox::indicator:checked {
    image:url(:/icon/own-tick.svg); background:#2d68db; border-color:#2d68db;
}
QDialog QCheckBox::indicator:indeterminate {
    image:url(:/icon/own-mixed.svg); background:#2d68db; border-color:#2d68db;
}
QDialog QCheckBox::indicator:disabled, QDialog QGroupBox::indicator:disabled {border-color:@line;}
QDialog QCheckBox::indicator:checked:disabled, QDialog QGroupBox::indicator:checked:disabled {background:@off;}
QDialog QCheckBox:focus, QDialog QRadioButton:focus {color:@accent;}
QDialog QGroupBox {
    background:@panel; border:1px solid @edge; border-radius:12px;
    padding:24px 10px 8px 10px; margin-top:1px; color:@accent; font-weight:600;
}
QDialog QGroupBox::title {
    subcontrol-origin:margin; subcontrol-position:top left; left:12px; top:5px;
    background:transparent; color:@accent; padding:0 2px;
}
QDialog QGroupBox::title:disabled {color:@off;}
QDialog QTabWidget::pane {
    background:@panel; border:1px solid @edge; border-radius:12px; top:0;
}
QDialog QTabBar {background:transparent; border:0;}
QDialog QTabWidget QTabBar::tab:top:!selected, QDialog QTabBar::tab {
    color:@soft; background:transparent; border:1px solid transparent;
    border-radius:8px; padding:6px 10px; margin:0 2px 5px 0;
}
QDialog QTabWidget QTabBar::tab:top:!selected:hover, QDialog QTabBar::tab:hover {color:@accent; background:@hover;}
QDialog QTabWidget QTabBar::tab:top:selected, QDialog QTabBar::tab:selected {border:1px solid transparent; border-radius:8px; padding:6px 10px; margin:0 2px 5px 0;color:@accent; background:@active; font-weight:600;}
QDialog QTabBar::tab:disabled {color:@off;}
QDialog QScrollArea, QDialog QScrollArea > QWidget, QDialog QScrollArea > QWidget > QWidget {
    border:0; background:transparent;
}
QDialog QLineEdit, QDialog QComboBox, QDialog QAbstractSpinBox,
QDialog QPlainTextEdit, QDialog QTextEdit {
    background:@field; color:@fg; border:1px solid @line; border-radius:7px;
    padding:4px 6px; selection-background-color:#2d66d7; selection-color:#ffffff;
}
QDialog QComboBox, QDialog QAbstractSpinBox {padding-right:17px;}
QDialog QLineEdit:hover, QDialog QComboBox:hover, QDialog QAbstractSpinBox:hover {border-color:@soft;}
QDialog QLineEdit:focus, QDialog QComboBox:focus, QDialog QAbstractSpinBox:focus,
QDialog QPlainTextEdit:focus, QDialog QTextEdit:focus {border-color:@accent;}
QDialog QLineEdit[invalid="true"], QDialog QComboBox[invalid="true"],
QDialog QAbstractSpinBox[invalid="true"], QDialog QPlainTextEdit[invalid="true"] {border-color:@red;}
QDialog QLineEdit:disabled, QDialog QComboBox:disabled, QDialog QAbstractSpinBox:disabled,
QDialog QTextEdit:disabled, QDialog QPlainTextEdit:disabled {
    background:@band; border-color:@edge; color:@off;
}
QDialog QAbstractSpinBox QLineEdit, QDialog QComboBox QLineEdit, QDialog QAbstractItemView QLineEdit {
    padding:0; margin:0; border:none; background:transparent;
}
QDialog QComboBox::drop-down {
    subcontrol-origin:padding; subcontrol-position:center right; width:18px; border:0; background:transparent;
}
QDialog QComboBox::down-arrow, QDialog QAbstractSpinBox::down-arrow {
    image:url(:/icon/own-down.svg); width:14px; height:14px;
}
QDialog QAbstractSpinBox::up-arrow {image:url(:/icon/own-up.svg); width:14px; height:14px;}
QDialog QComboBox QAbstractItemView {
    color:@fg; background:@panel; border:1px solid @line; padding:3px; outline:none;
    selection-background-color:@active; selection-color:@accent;
}
QDialog QPushButton, QMessageBox QPushButton, QDialogButtonBox QPushButton {
    color:@fg; background-color:@panel; border:1px solid @line;
    padding:5px 11px; border-radius:8px; min-height:16px;
}
QDialog QPushButton:hover, QDialogButtonBox QPushButton:hover {
    background-color:@hover; color:@accent; border-color:@accent;
}
QDialog QPushButton:focus, QDialogButtonBox QPushButton:focus {border-color:@accent;}
QDialog QPushButton:pressed, QDialog QPushButton:checked {background-color:@active; color:@accent;}
QDialogButtonBox QPushButton {min-width:52px;}
QDialogButtonBox QPushButton:default,
QDialog QPushButton#new_route, QDialog QPushButton#new_list, QDialog QPushButton#otp_import,
QDialog#DialogManageGroups QPushButton#add {
    background-color:#2d68db; border-color:#2d68db; color:#ffffff; font-weight:600;
}
QDialogButtonBox QPushButton:default:hover,
QDialog QPushButton#new_route:hover, QDialog QPushButton#new_list:hover, QDialog#DialogManageGroups QPushButton#add:hover,
QDialog QPushButton#otp_import:hover {background-color:#2056be; border-color:#2056be; color:#ffffff;}
QDialog QPushButton#delete_route, QDialog QPushButton#remove {
    color:@red; border-color:@edge; background-color:@panel;
}
QDialog QPushButton#delete_route:hover, QDialog QPushButton#remove:hover {
    border-color:@red; background-color:@danger; color:@red;
}
QDialog QPushButton:disabled, QDialog QDialogButtonBox QPushButton:disabled {background-color:@band; color:@off; border-color:@edge;}
QDialog QPushButton#new_route:disabled, QDialog QPushButton#new_list:disabled, QDialog QPushButton#remove:disabled,
QDialog QPushButton#delete_route:disabled,
QDialog QPushButton#otp_import:disabled, QDialog#DialogManageGroups QPushButton#add:disabled {
    background-color:@band; color:@off; border-color:@edge;
}
QDialog QToolButton {border:1px solid transparent; background:transparent; color:@accent; border-radius:6px; padding:3px;}
QDialog QToolButton:hover, QDialog QToolButton:checked {background:@active; border-color:@edge;}
QDialog QToolButton:disabled {color:@off;}
QDialog QLineEdit QToolButton, QDialog QTabBar QToolButton {padding:0; border:0;}
QDialog QListView, QDialog QTreeView, QDialog QTableView {
    outline:none; border:1px solid @edge; border-radius:9px; color:@fg; background:@panel;
    gridline-color:@edge; alternate-background-color:@band; selection-background-color:@active;
    selection-color:@accent;
}
QDialog QAbstractItemView::item:selected {color:@accent; background:@active;}
QDialog QAbstractItemView::item:hover:!selected {background:@hover;}
QDialog QHeaderView, QDialog QTableCornerButton::section {background:@band; border:0;}
QDialog QHeaderView::section {background:@band; color:@soft; padding:4px 5px; border:0; border-bottom:1px solid @edge;}
QDialog QListWidget#route_profiles {padding:4px;}
QDialog QListWidget#route_profiles::item {padding:5px 8px; border-radius:6px;}
QDialog#DialogManageGroups QListWidget {background:transparent; border:none; outline:none; spacing:3px;}
QDialog#DialogManageGroups QListWidget::item {background:@panel; border:1px solid @edge; border-radius:12px;}
QDialog#DialogManageGroups QListWidget::item:selected {background:@active; border-color:@accent;}
QWidget#GroupItem QLabel#name {font-weight:600; color:@fg;}
QWidget#GroupItem QLabel#type {color:@accent; background-color:@active; padding:3px 7px; border-radius:6px;}
QWidget#GroupItem QLabel#url, QWidget#GroupItem QLabel#subinfo {color:@soft;}
QDialog QScrollBar:vertical {width:10px; background:transparent; margin:0;}
QDialog QScrollBar:horizontal {height:10px; background:transparent; margin:0;}
QDialog QScrollBar::handle {background:@line; border-radius:5px; min-height:26px; min-width:26px;}
QDialog QScrollBar::handle:hover {background:@soft;}
QDialog QScrollBar::add-line, QDialog QScrollBar::sub-line {height:0; width:0;}
QDialog QScrollBar::add-page, QDialog QScrollBar::sub-page {background:transparent;}
QDialog QProgressBar {border:0; background:@edge; color:@fg; border-radius:5px; text-align:center;}
QDialog QProgressBar::chunk {background:#427cf3; border-radius:5px;}
QMenu {background:@panel; border:1px solid @line; color:@fg; padding:5px; border-radius:10px;}
QMenu::item {padding:6px 24px 6px 28px; margin:1px; border-radius:6px; background:transparent;}
QMenu::item:selected {background:@active; color:@accent;}
QMenu::item:disabled {color:@off;}
QMenu::separator {height:1px; background:@edge; margin:4px 9px;}
QToolTip {color:@fg; background-color:@panel; padding:6px; border:1px solid @line;}
QMessageBox QLabel#qt_msgbox_label {padding:4px; font-weight:600;}
QMessageBox QLabel#qt_msgbox_informativelabel {color:@soft;}
)QSS"));
}
