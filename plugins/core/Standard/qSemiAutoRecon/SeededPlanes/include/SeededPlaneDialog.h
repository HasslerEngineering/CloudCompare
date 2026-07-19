#pragma once

#include "SeedVisualizationManager.h"

// S0: only needed for the SeededPlanesPresetEntry POD type (setConfigOptions()'s parameter) --
// PluginConfig itself is never instantiated/used here, qSemiAutoReconPlugin owns that (S0 design
// decision: "der Config-Loader kennt nur Key/Wert-Paare je Reiter", this dialog knows its own
// controls).
#include "../../include/PluginConfig.h"

#include <QDialog>
#include <QVariantMap>

#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QTableWidget;
class QCloseEvent;
class QKeyEvent;
class QDoubleSpinBox;
class QSpinBox;
class QShortcut;

struct SeedRegion;
struct FittedPlane;
struct RgbColor;
class SeedGroupPalette;

class SeededPlaneDialog : public QDialog
{
	Q_OBJECT

public:
	explicit SeededPlaneDialog(QWidget* parent = nullptr);

	void setActiveCloudName(const QString& cloudName);
	void setCaptureMode(bool active);
	void setIdleStatusMessage(const QString& message);
	void setDefaultSeedRadius(double radius);
	//! T28: 'groupPalette' resolves each seed's group color/palette-index for the new Color
	//! column's swatch + dropdown (see createGroupColorComboBox()).
	void updateSeeds(const std::vector<SeedRegion>& seeds, const std::vector<FittedPlane>& fittedPlanes, const SeedGroupPalette& groupPalette);
	double seedRadius() const;
	int pickTolerancePixels() const;

	bool regionGrowingEnabled() const;
	//! <= 0 means "use the seed capture radius" (T9: decoupled from it by default).
	double regionGrowingGrowthRadius() const;
	//! <= 0 means "let the plugin auto-compute a per-seed default from the initial RMS".
	double regionGrowingMaxNormalDistance() const;
	//! 0 disables the patch orientation/planarity gates.
	double regionGrowingMaxNormalAngleDeg() const;
	//! <= 0 means unlimited. Area of the projected 2D bounding box (T9: replaces the old
	//! point-count limit).
	double regionGrowingMaxArea() const;
	//! T25: false (default) = original refitEveryNPoints cadence, bit-identical to pre-T25
	//! growth. True = refit once per BFS growth ring instead, with the seed-offset rollback
	//! check below active.
	bool regionGrowingAdaptiveRefit() const;
	//! T25: 0 disables the seed-offset rollback check (only consulted when
	//! regionGrowingAdaptiveRefit() is true).
	double regionGrowingMaxSeedOffset() const;
	//! B34b: absolute RMS (project unit, meters) at or below which a seed's color marker is green
	//! (default 0.005 m == 5 mm, see SeedColorMapping.h's kDefaultGreenThresholdMeters doc comment
	//! for the root-cause rationale -- was an rms/ndt RATIO factor of 0.6 2026-07-13 (B34a) to
	//! 2026-07-13 (same-day B34b fix), 0.005 (ALSO a ratio, despite the numeric coincidence with
	//! this method's current absolute-meters default) 2026-07-10 to 2026-07-13, 0.5 before that).
	//! Spinbox displays/edits this value in millimeters (see SeededPlaneDialog.cpp); this getter
	//! returns the converted meters value ready for SeedColorMapping::classify().
	double rmsColorGreenThresholdMeters() const;
	//! B34b: absolute RMS (project unit, meters) at or above which a seed's color marker is red
	//! (default 0.02 m == 20 mm, see SeedColorMapping.h's kDefaultRedThresholdMeters doc comment).
	//! RMS values strictly between the green and red threshold are yellow. Spinbox displays/edits
	//! this value in millimeters; this getter returns the converted meters value.
	double rmsColorRedThresholdMeters() const;
	//! T27: current sphere color mode selection (default RmsQuality).
	SeedSphereColorMode sphereColorMode() const;
	//! Displays the last auto-computed normal distance as an informational label only (T9:
	//! no longer written back into the input field, so a later seed can't silently inherit an
	//! earlier seed's auto threshold).
	void setLastUsedNormalDistance(double distance);

	//! Sets the "Show markers" checkbox state without emitting showMarkersToggled().
	void setShowMarkers(bool visible);
	bool showMarkers() const;

	//! S0: called once per qSemiAutoReconPlugin::doAction() activation (i.e. every time the
	//! plugin dialog is opened, see PluginConfig's doc comment for the "no qCC restart needed"
	//! reload semantics). 'configFilePath' is only used for the preset dropdown's tooltip;
	//! 'jsonDefaults' is PluginConfig::seededPlanesDefaults() (a possibly-partial map -- missing
	//! keys keep this dialog's own code default, untouched); 'presets' is
	//! PluginConfig::seededPlanesPresets(). Populates the preset dropdown ("(Defaults)" + one
	//! entry per preset, in file order) and applies the resolved defaults (code defaults overlaid
	//! by 'jsonDefaults') to every control, exactly like selecting "(Defaults)" would -- see
	//! applyResolvedPreset().
	void setConfigOptions(const QString& configFilePath, const QVariantMap& jsonDefaults, const std::vector<SeededPlanesPresetEntry>& presets);

	//! Displays the dwell-timer neighborhood analysis (point count, RMS, eigenvalue ratio).
	void showDwellAnalysis(int pointCount, float rmsError, float eigenValueRatio, bool warning);
	//! Resets the dwell analysis display to its neutral placeholder (called on movement/end).
	void clearDwellAnalysis();

	//! Enables/disables the "Keep Results" button (no fitted results to keep otherwise).
	void setKeepResultsEnabled(bool enabled);
	void setUndoEnabled(bool enabled);

signals:
	void captureSeedRequested();
	void runFitForAllSeedsRequested();
	void refitAllSeedsRequested();
	void clearSeedsRequested();
	void removeSeedRequested(int seedId);
	void keepResultsRequested();
	void undoRequested();
	void showMarkersToggled(bool visible);
	//! T27: fires whenever the "Sphere color mode" combo box selection changes.
	void sphereColorModeChanged(SeedSphereColorMode mode);
	void seedRadiusChanged(double radius);
	void escapePressed();
	void dialogClosed();
	//! T28: fires when "Assign group" is confirmed for the currently multi-selected table rows.
	//! 'targetGroupId' is either an existing group id (chosen from the list of groups already
	//! present) or a brand-new id the caller (SeededPlanePlugin) has never seen -- the receiver
	//! treats both cases identically (SeedManager doesn't pre-register group ids, they only exist
	//! implicitly as SeedRegion::groupId values), so no separate "isNewGroup" flag is needed.
	void assignGroupRequested(const std::vector<int>& seedIds, int targetGroupId);
	//! T28 (D12): fires when the user picks a fixed palette entry for one group's color dropdown
	//! (any row of that group). Mutually exclusive with groupCustomColorChosen() below -- mirrors
	//! SeedGroupPalette's own palette-index-vs-custom-color distinction.
	void groupColorPaletteIndexChanged(int groupId, int paletteIndex);
	//! T28 (D12): fires when the user confirms a color in the "Custom..." picker for one group.
	void groupCustomColorChosen(int groupId, const RgbColor& color);
	//! T28 (D13 Stufe 1): fires whenever the set of table rows selected by the user changes,
	//! carrying every currently-selected row's seed id (multi-selection, D13/P12 point 4).
	void selectedSeedIdsChanged(const std::vector<int>& seedIds);

protected:
	void closeEvent(QCloseEvent* event) override;
	void keyPressEvent(QKeyEvent* event) override;

private:
	//! T24: matches by seedId for ungrouped seeds (groupId <= 0); for a grouped seed, matches
	//! the one FittedPlane entry that shares its groupId (the group's shared result).
	const FittedPlane* findPlaneForSeed(int seedId, int groupId, const std::vector<FittedPlane>& fittedPlanes) const;
	void onRemoveSeedClicked();
	void updateRemoveButtonState();
	//! U1: creates (once, lazily) the on-demand "Show seed table..." window and reparents
	//! m_seedTable/m_removeSeedButton into it -- see this class' header doc comment above
	//! m_seedTableWindow for the full rationale.
	void ensureSeedTableWindow();
	void onShowSeedTableClicked();
	//! T23: Space toggles capture, exactly like clicking m_captureButton (same
	//! captureSeedRequested() signal), except while an input widget (spinbox, table) has
	//! focus, and only while the dialog is actually visible.
	void onSpaceShortcutActivated();
	//! T27: translates the combo box's current row index into a SeedSphereColorMode and emits
	//! sphereColorModeChanged().
	void onSphereColorModeIndexChanged(int index);
	//! T28: gathers the seed ids of every currently-selected table row and emits
	//! selectedSeedIdsChanged() (D13 Stufe 1) as well as updates m_assignGroupButton's enabled
	//! state (needs >= 1 selected row) alongside the existing m_removeSeedButton logic.
	void onSeedTableSelectionChanged();
	//! T28: opens a small modal prompt to pick an existing group id or create a new one for the
	//! currently-selected table rows, then emits assignGroupRequested().
	void onAssignGroupClicked();
	//! T28: builds/refreshes one row's per-group color dropdown (palette entries + "Custom...")
	//! and pre-selects the entry matching 'paletteIndex'/'isCustom' -- shared by updateSeeds() for
	//! every row so newly (re-)grouped rows always show a dropdown consistent with the palette.
	QComboBox* createGroupColorComboBox(int groupId, int paletteIndex, bool isCustom, const RgbColor& customColor);
	//! T28: translates a row color-combo-box selection into groupColorPaletteIndexChanged() or
	//! (for "Custom...") opens QColorDialog and emits groupCustomColorChosen() on acceptance.
	void onGroupColorComboBoxChanged(int groupId, QComboBox* comboBox, int index);
	//! S0: this dialog's own code defaults (the same literals set in the constructor), as a
	//! key/value map keyed exactly like PluginConfig's defaults/preset maps -- the base layer that
	//! m_jsonDefaults and then a preset's own values get overlaid onto (see applyResolvedPreset()),
	//! so switching presets always fully resolves every control instead of leaving a previous
	//! preset's value behind for a key the new preset/defaults section doesn't mention.
	static QVariantMap codeDefaultsMap();
	//! S0: applies 'values' to every control it has a recognized key for (unrecognized/absent keys
	//! are simply left untouched -- PluginConfig has already warned about/dropped unrecognized
	//! keys before this is ever called). Values blocked from re-emitting their own change signals
	//! while applying (same QSignalBlocker convention as setShowMarkers()).
	void applyConfigValues(const QVariantMap& values);
	//! S0: resolves index 0 ("(Defaults)") to codeDefaultsMap() overlaid by m_jsonDefaults, or
	//! index > 0 to that PLUS the (index-1)th preset's own values overlaid on top -- then applies
	//! the fully resolved map via applyConfigValues(). Called on dropdown selection changes and
	//! once from setConfigOptions() itself (index 0).
	void applyResolvedPreset(int presetComboBoxIndex);
	void onPresetComboBoxIndexChanged(int index);

private:
	QLabel* m_activeCloudLabel;
	QLabel* m_statusLabel;
	QLabel* m_dwellAnalysisLabel;
	QLabel* m_lastUsedNormalDistanceLabel;
	QPushButton* m_showSeedTableButton;
	//! U1: on-demand, non-modal window (QDialog(this, Qt::Tool), T18 pattern) that hosts
	//! m_seedTable + m_removeSeedButton once opened -- lazily created on first click of
	//! m_showSeedTableButton (nullptr until then), kept alive (hidden, not deleted) afterwards
	//! for the rest of the session so its user-resized size is remembered (Qt keeps a hidden
	//! QWidget's size across hide()/show() on the SAME instance -- no separate QSize bookkeeping
	//! needed, same "instance kept alive across sessions" precedent as SeededPlaneDialog itself,
	//! see SeededPlanePlugin::activateForEmbedding()). Resizable (no fixed-size constraint of its
	//! own) and closes automatically when this dialog closes (see closeEvent()).
	QDialog* m_seedTableWindow;
	QPushButton* m_captureButton;
	QPushButton* m_runFitButton;
	QPushButton* m_refitAllButton;
	QPushButton* m_clearSeedsButton;
	QPushButton* m_removeSeedButton;
	QPushButton* m_keepResultsButton;
	QPushButton* m_undoButton;
	QDoubleSpinBox* m_seedRadiusSpinBox;
	QSpinBox* m_pickToleranceSpinBox;
	QCheckBox* m_showMarkersCheckBox;
	QCheckBox* m_regionGrowingCheckBox;
	QDoubleSpinBox* m_growthRadiusSpinBox;
	QDoubleSpinBox* m_maxNormalDistanceSpinBox;
	QDoubleSpinBox* m_maxNormalAngleSpinBox;
	QDoubleSpinBox* m_maxAreaSpinBox;
	QCheckBox* m_adaptiveRefitCheckBox;
	QDoubleSpinBox* m_maxSeedOffsetSpinBox;
	//! B34b: displays/edits in millimeters (project unit is meters, see
	//! rmsColorGreenThresholdMeters()/rmsColorRedThresholdMeters()).
	QDoubleSpinBox* m_rmsColorGreenThresholdSpinBoxMm;
	QDoubleSpinBox* m_rmsColorRedThresholdSpinBoxMm;
	QComboBox* m_sphereColorModeComboBox;
	//! S0: "(Defaults)" + one entry per JSON preset (setConfigOptions()), Reiter-1-only per the
	//! task spec (point 2: no dropdown on the other two tabs).
	QComboBox* m_presetComboBox;
	//! S0: PluginConfig::seededPlanesDefaults() as last handed to setConfigOptions() -- the middle
	//! layer of applyResolvedPreset()'s three-way overlay (code defaults -> this -> preset).
	QVariantMap m_jsonDefaults;
	//! S0: PluginConfig::seededPlanesPresets() as last handed to setConfigOptions(), in the same
	//! order as the dropdown's entries after "(Defaults)".
	std::vector<SeededPlanesPresetEntry> m_presets;
	QTableWidget* m_seedTable;
	//! T28: opens the "Assign group" prompt for the table's current (possibly multi-row)
	//! selection. Lives next to m_removeSeedButton in the seed table demand window.
	QPushButton* m_assignGroupButton;
	QShortcut* m_captureToggleShortcut;
	QString m_idleStatusMessage;
};
