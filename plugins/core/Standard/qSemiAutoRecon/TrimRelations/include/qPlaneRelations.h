#pragma once

#include "PlanarEntityAdapter.h"
#include "RelationEngine.h"
#include "WorkingFrame.h"

#include <ccGLWindowInterface.h>
#include <ccPickingListener.h>
#include <ccStdPluginInterface.h>

#include <QAction>
#include <QElapsedTimer>
#include <QPointer>
#include <QStringList>
#include <QVariantMap>

#include <utility>
#include <vector>

class ccHObject;
class ccPointCloud;
class ccPolyline;
class PlaneRelationsDialog;

//! Computes pairwise relations (intersection edges, angles, parallel distances) between
//! planar entities, independently of the plugin that produced them (source-agnostic:
//! geometry is the contract, metadata is enrichment only).
//! M2: no longer independently plugin-registered (Q_INTERFACES/Q_PLUGIN_METADATA removed) --
//! qSemiAutoReconPlugin is now the one registered ccStdPluginInterface for this DLL (a Qt plugin
//! DLL can only have ONE Q_PLUGIN_METADATA entry point, see M1's SeededPlanePlugin precedent and
//! docs/session-handoff.md V60c). This class still derives from ccStdPluginInterface purely for
//! its convenience members (m_app via setMainAppInterface(), getIcon()/getDescription()) and is
//! instantiated/driven directly by qSemiAutoReconPlugin as an internal "Trim & Relations" tab
//! controller. Class name deliberately unchanged (Batch 3 territory).
class qPlaneRelations : public QObject, public ccStdPluginInterface, public ccPickingListener
{
	Q_OBJECT

public:
	explicit qPlaneRelations(QObject* parent = nullptr);
	~qPlaneRelations() override = default;

	void onNewSelection(const ccHObject::Container& selectedEntities) override;
	QList<QAction*> getActions() override;

	//! M2: lazily creates (if needed) and wires up the Trim & Relations dialog widget, exactly
	//! like the pre-merge doAction() did, but returns the widget instead of show()/raise()/
	//! activateWindow()-ing it as a top-level window -- the qSemiAutoRecon wrapper embeds it into
	//! its "Trim & Relations" tab instead (embedded once; later calls just skip re-wiring and
	//! return the same widget, mirroring the pre-merge "already open -> just refocus" shortcut,
	//! same pattern as SeededPlanePlugin::activateForEmbedding(), M1). Returns nullptr (nothing
	//! to embed, error already logged) if the selection guard fails (empty selection) on first
	//! activation.
	PlaneRelationsDialog* activateForEmbedding();

	//! M2/V61: called by the outer qSemiAutoRecon tab container when the user switches away from
	//! the "Trim & Relations" tab while an interactive mode (Pick & Trim/Close Corner) is active --
	//! aborts it cleanly via the existing stopInteractiveMode() (full teardown: picking-hub
	//! listener, event filter, interaction mode restore; never closes the dialog itself, so this
	//! is always tab-switch-safe unlike ESC's dialog-closing "stage 2"). No-op if no interactive
	//! mode is active. Mirrors SeededPlanePlugin::abortActiveGestureForTabSwitch() (M1).
	void abortActiveGestureForTabSwitch();

	//! R9: catches Escape on the interactive mode's GL widget (installed/removed alongside
	//! the mode itself -- see AGENTS.md T17 ESC-ladder fact).
	bool eventFilter(QObject* watched, QEvent* event) override;

	//! R9 (ccPickingListener): fired by ccPickingHub on every genuine click while the mode's
	//! picking is enabled -- the window's own click-vs-drag discrimination (F6-F10 facts,
	//! projectPlan.md Abschnitt 3) means this is never called for a rotation drag.
	void onItemPicked(const ccPickingListener::PickedItem& pickedItem) override;

protected slots:
	void onComputeRequested();

	//! R9: two-stage semantics (see AGENTS.md T17): no mode active -> start it; mode active
	//! with an anchor set -> cancel just the current gesture; mode active without an anchor ->
	//! exit the mode. R12a: Pick Pair itself is gone (removed ersatzlos); this is now the only
	//! two-click gesture, "Close Corner" (three clicks) has its own handler below.
	void onPickTrimButtonClicked();
	//! R11b (B16): same two-stage semantics, for "Close Corner" (three clicks instead of
	//! two -- see handleCloseCornerPick()). Switches away from Pick & Trim if that is
	//! currently active instead.
	void onCloseCornerButtonClicked();
	//! R16 (Bohrungsmarker): same two-stage semantics (switch-mode / start / exit -- see
	//! onPickTrimButtonClicked()'s doc comment), for "Mark Hole". Unlike Pick & Trim/Close Corner
	//! there is no "cancel just the current gesture" middle state -- Mark Hole is a ONE-click
	//! gesture (see handleMarkHolePick()), so the only two states are mode-active/mode-inactive.
	void onMarkHoleButtonClicked();
	//! R9: the dialog was closed while the interactive mode was active -- full teardown.
	void onDialogClosingWhileActive();

	//! R9: rubber-band tracking between the two clicks (connected only while the interactive
	//! mode is active).
	void onInteractiveMouseMoved(int x, int y, Qt::MouseButtons buttons);
	void onInteractiveWindowAboutToClose(ccGLWindowInterface* window);

	//! R9e/R9j: "Hide point clouds" checkbox toggled -- hides/restores every non-plugin-owned
	//! point cloud in the DB tree, so occluding cloud points stop blocking plane picks (B1
	//! finding). See collectObstructingClouds()/V5 in session-handoff.md.
	void onHidePointCloudsToggled(bool checked);

	//! R9h: "Update Corners" button -- recomputes corner points from ALL edges (auto AND
	//! interactive) already present under the current selection's results root, without
	//! creating or modifying any edge. See updateCorners()/V7-V8 in session-handoff.md.
	void onUpdateCornersRequested();

	//! R9g: "Hide planes" checkbox toggled -- hides/restores the currently selected planar
	//! candidates themselves (B6). Deliberately independent of the interactive mode's
	//! lifecycle (see PlaneRelationsDialog::hidePlanesToggled doc comment).
	void onHidePlanesToggled(bool checked);

	//! R11a (B15): "Undo"/Ctrl+Z -- reverts the most recent interactive action (Pick & Trim,
	//! Pick Pair edge). No-op (button/shortcut both disabled, see updateUndoButtonState())
	//! while the stack is empty or a gesture is in progress.
	void onUndoRequested();
	//! R11h (B23): "Redo"/Ctrl+Y -- re-applies the most recently undone action, purely from
	//! snapshots (no recomputation). No-op while the redo stack is empty or a gesture is in
	//! progress (same guard as onUndoRequested()).
	void onRedoRequested();

	//! S1: "Regularize planes..." button (Automatic group). Two-stage flow (Johannes, 2026-07-19):
	//! analyzes the current selection via PlaneRegularizer::computeProposals(), shows the mandatory
	//! RegularizeReportDialog (nothing in the scene is touched yet), and -- only if the user clicks
	//! "Apply" -- rotates every checked plane's boundary about its own centroid onto the reported
	//! exact normal (createRegularizedFacetEntity()), supersedes its source, refreshes affected
	//! edges/corners via the EXISTING maintainAffectedEdges()/rebuildCornersFromExistingEdges()
	//! machinery (no new relations/corners code path), and pushes ONE combined UndoEntry for the
	//! whole run (same "atomic multi-entity action" pattern performCloseCorner() already
	//! established -- UndoEntry natively supports multiple createdEntityUids/
	//! supersededSourceUids/deletedSourceSnapshots per entry, so no new undo mechanism was needed).
	void onRegularizePlanesRequested();

	//! R13: "Export DXF..." button. Same scoping convention as onUpdateCornersRequested()
	//! (current selection's common ancestor -> its results root for edges/corners); facet
	//! outlines are gathered from the whole selection via PlanarEntityAdapter::collect(), not
	//! just the results root (facets live as siblings of their source, not under the root --
	//! see PlanarEntityAdapter.cpp). Opens its own QFileDialog::getSaveFileName(); writes the
	//! DXF via DxfExporter and, if requested, the CSV companion via DxfCsvBuilder.
	void onExportDxfRequested();

	//! S2: "Define frame..." button -- same two-stage semantics as onPickTrimButtonClicked()
	//! (start / cancel-current-pick / exit), see that method's doc comment.
	void onDefineFrameButtonClicked();
	//! S2: "Delete frame" button -- removes the combo's current selection from the project.
	void onDeleteFrameRequested();
	//! S2: the dialog's "Active frame:" combo selection changed (user action) -- persists the new
	//! active-frame choice onto the Working Frames root's metadata (see
	//! findOrCreateWorkingFramesRoot()) so it is read back correctly at export time and survives a
	//! later dialog re-open/.bin reload.
	void onActiveWorkingFrameChanged(const QString& name);

private:
	//! R10b/R11b (R12a: down to two since Pick Pair's removal): which interactive gesture is
	//! active while m_interactiveModeActive is true (V13: single shared mode/anchor/overlay
	//! state machine, not a separate parallel member set per gesture). Declared first in the
	//! private section so every member declaration below it (which uses this type as a
	//! parameter, e.g. startInteractiveMode()) can see it -- unlike member function BODIES,
	//! plain member declarations don't get the "complete-class" deferred-lookup treatment.
	enum class InteractiveGesture
	{
		//! R12a: Pick Pair (the original two-click "just force an edge" gesture) has been
		//! removed ersatzlos -- Pick & Trim/Close Corner cover the use case. PickTrim is
		//! therefore the default/first gesture now (see m_gesture's constructor init and
		//! stopInteractiveMode()'s reset).
		PickTrim,
		//! R11b (B16): three-click "Close Corner" -- see m_cornerAnchors.
		CloseCorner,
		//! R16 (Bohrungsmarker): one-click "Mark Hole" -- see handleMarkHolePick(). Uses neither
		//! m_hasAnchor/m_anchorEntity (Pick & Trim's single anchor) nor m_cornerAnchors (Close
		//! Corner's list); its own hover-ring preview is a separate overlay (m_holeRingPreview
		//! etc.), not the shared rubber-band/anchor-marker pair those two other gestures use.
		MarkHole,
		//! S2 (Arbeitskoordinatensystem): "Define frame" -- two clicks (floor, then wall facet),
		//! plus an optional third (origin on the floor) depending on the user's choice in
		//! DefineWorkingFrameDialog (shown right after click 2). Uses its own small anchor list
		//! (m_frameAnchors), not m_cornerAnchors (a different struct: this gesture also needs the
		//! resolved PlanarSurface, not just the click point, see handleDefineFramePick()).
		DefineFrame
	};

	//! R12c: every handlungsrelevante status message (aborts, no-ops, skips, overridden trims,
	//! deleted edges, invalid anchors -- anything setStatusMessage() shows the user about an
	//! actual outcome) also goes to the CC console via this, prefixed uniformly with
	//! "[qPlaneRelations] " -- purely informative state indicators ("mode active", per-click
	//! guidance during an in-progress gesture) are deliberately NOT routed through this (would
	//! be noise, not signal). No-op if `m_app` is null.
	void logToConsole(const QString& message) const;
	void configureB27Trace();
	void traceB27(const QString& message);

	//! Collects the current selection, runs the RelationEngine and rebuilds the "Plane
	//! Relations" results. R18 (user decision 2026-07-12, option a): builds NO auto
	//! intersection-edge entities and no auto corner markers anymore -- only the pairwise
	//! classification (table/status line) plus the gesture-derived corner stage (see
	//! rebuildCornersFromExistingEdges()). The previous run's -- or a pre-R18 scene's --
	//! "auto" entities are still deterministically swept (Replace-Semantik, now with
	//! purgeEntityFromTrackedState() discipline).
	void computeAndBuildResults(const RelationParams& params);
	//! R9h: "Update Corners" button implementation, also the corner stage of Close Corner and
	//! (since R18) Compute Relations. R18: resolves ONLY the Interactive subfolder's gesture
	//! edges (no longer root's direct auto edges -- those entities are gone; legacy ones must
	//! not resurrect corners on stale geometry, B32) against `collected`, runs
	//! computeCornerPoints() on that set, and replaces only the "auto" corner-point entities
	//! under `root`. Never creates or mutates an edge. Returns the new corner count.
	int rebuildCornersFromExistingEdges(ccHObject* root, const std::vector<PlanarEntityAdapter::CollectedEntity>& collected,
	                                    const std::unordered_map<unsigned, unsigned>& supersessionRedirects,
	                                    const RelationParams& params, QStringList* skippedEdgeNames);
	//! R9h: resolves every `ccPolyline` child of `group` into a corner-detection-ready
	//! PlaneRelation (via resolveEdgeRelation()), appending to `outRelations`. Unresolvable
	//! edges are skipped and (if `skippedEdgeNames` is non-null) recorded by name for a status
	//! hint. Shared by rebuildCornersFromExistingEdges() (corner stage),
	//! computeAndBuildResults() (reads back the Interactive subfolder only, to build the
	//! exclude-pairs set and feed the corner step -- see R9h) and, since R18,
	//! onExportDxfRequested() (same resolution for the live-computed EDGES/CORNERS content).
	//! R20: `stableIdFallbackCount` (optional, default nullptr) is incremented once per edge
	//! resolved only via resolveEdgeRelation()'s SASR.EntityId fallback -- a diagnostic count for
	//! computeAndBuildResults()'s/rebuildCornersFromExistingEdges()'s own trace output ("N
	//! edge(s) recovered via the .bin-stable id after a reload"), not read by any other logic.
	void collectResolvedEdgeRelations(ccHObject* group, const std::vector<PlanarEntityAdapter::CollectedEntity>& collected,
	                                  const std::unordered_map<unsigned, unsigned>& supersessionRedirects,
	                                  std::vector<PlaneRelation>& outRelations, QStringList* skippedEdgeNames,
	                                  int* stableIdFallbackCount = nullptr) const;
	//! R9h: reconstructs a corner-detection-ready PlaneRelation from an existing edge entity
	//! (auto or interactive), resolving its two source planes by unique ID (not name -- see V7)
	//! against `collected`, and reading edgeStart/edgeEnd directly off the polyline's own
	//! geometry (not recomputed). Returns false (leaving `outRelation` untouched) if the edge
	//! predates the SourceA/BUniqueID metadata (legacy edge) or references a plane outside
	//! `collected` AND unreachable via `supersessionRedirects` (R10f/B13: a source that Pick &
	//! Trim has since superseded is redirected, iteratively/chained, to the current facet that
	//! replaced it, bounded by kMaxSupersessionRedirectDepth to rule out any (in practice
	//! impossible, since a facet's own UniqueID is assigned after -- and can't equal -- the
	//! source it replaces) redirect cycle) AND unresolvable via the R20 SASR.EntityId fallback
	//! (see the .cpp's resolveStableEntityId(), the ordinary path for an edge that survived a
	//! .bin reload, V82). `usedStableIdFallback` (optional, default nullptr): set to true if
	//! either side only resolved via that R20 fallback -- callers use this purely for a
	//! diagnostic trace, not to change behaviour.
	bool resolveEdgeRelation(ccPolyline* edge, const std::vector<PlanarEntityAdapter::CollectedEntity>& collected,
	                         const std::unordered_map<unsigned, unsigned>& supersessionRedirects,
	                         PlaneRelation& outRelation, bool* usedStableIdFallback = nullptr) const;
	//! R9h: read-only counterpart to findOrCreateInteractiveGroup() -- returns nullptr instead
	//! of creating the subfolder if it doesn't exist yet.
	ccHObject* findInteractiveGroup(ccHObject* root) const;
	//! R18: only ever called with interactive=true nowadays (gesture edges) -- Compute
	//! Relations no longer creates auto "IntersectionEdge" entities (user decision
	//! 2026-07-12, option a). The parameter is kept explicit (no default) so any future
	//! auto-entity call site is a deliberate decision.
	//! R20: also backfills/reads SASR.EntityId on `entityA`/`entityB` (ensureEntityId(), not
	//! const-safe -- see that method's doc comment) and writes it as SASR.Edge.FacetIdA/B, the
	//! .bin-stable counterpart to SourceA/BUniqueID above.
	ccPolyline* createEdgeEntity(const PlaneRelation& relation, ccHObject* entityA,
	                             ccHObject* entityB, bool interactive);
	//! R20: signature changed from (nameA/B/C : QString) to the source entities themselves --
	//! names are still read off `entityA/B/C->getName()` for the existing PlaneRelations.SourceA/
	//! B/C metadata, and ensureEntityId() additionally backfills/reads each entity's stable
	//! SASR.EntityId, written as SASR.Corner.FacetIdA/B/C (sole call site:
	//! rebuildCornersFromExistingEdges()).
	ccPointCloud* createCornerEntity(const CornerPoint& corner, ccHObject* entityA,
	                                 ccHObject* entityB, ccHObject* entityC);

	//! R10b: builds a ccFacet from a trimConvexPolygon() result polygon (Plan A, R10-V0),
	//! named "<source> (trimmed)", attached as a SIBLING of `sourceEntity` (same parent, not
	//! under the results root -- unlike edges/corners). Returns nullptr (nothing attached) on
	//! failure. Does not touch `sourceEntity` itself (see supersedeEntity()).
	//! R11i (B21): `appliedConstraints` are the real trim cut(s) THIS creation step itself
	//! applied (one for performTrim(), two -- chained -- for performCloseCorner()'s per-surface
	//! double trim), already keep-oriented (see TrimConstraint's doc comment). Written onto the
	//! new facet's metadata as `chain(sourceEntity) + appliedConstraints` (same accumulation
	//! pattern as TrimSourceChain, R11d) so a later Close Corner run on this facet knows every
	//! cut it has ever survived, not just the ones from this one call.
	//! R11k: `overriddenConstraints` (default empty) are entries -- from either
	//! `chain(sourceEntity)` or `appliedConstraints` -- that performCloseCorner() overrode for
	//! this operation (expandConvexPolygonToPoint()'s own ExpandToPointResult::
	//! overriddenConstraints). Stripped from the final metadata: an overridden constraint must
	//! not haunt the next operation on this facet as a ghost gate.
	ccHObject* createTrimmedFacetEntity(ccHObject* sourceEntity, const PlanarSurface& sourceSurface,
	                                    const std::vector<CCVector3d>& polygon, ccHObject* cutterEntity,
	                                    const CCVector3d& keepPoint,
	                                    const std::vector<TrimConstraint>& appliedConstraints = {},
	                                    const std::vector<TrimConstraint>& overriddenConstraints = {});

	//! S1: builds a ccFacet from a PlaneRegularizer::rotateBoundaryToNormal() result (a pure
	//! rotation of `sourceEntity`'s own boundary about its centroid -- no cutter involved, unlike
	//! createTrimmedFacetEntity()). Reuses createTrimmedFacetEntity()'s exact provenance metadata
	//! keys (PlaneRelations.TrimSourceUniqueID/TrimSourceChain/TrimConstraints, see that method's
	//! doc comment) so every downstream mechanism that already understands a plugin-owned trim
	//! facet (supersedeSource()'s delete-vs-hide decision, lineage/supersession redirects, edge/
	//! corner maintenance) treats a regularized facet identically -- no TrimCutterUniqueID is
	//! written (there is no cutter; grep-verified nothing else reads that key). `snapKindLabel`/
	//! `deviationDeg`/`familyLeaderEntity` (nullptr if not applicable/is itself the leader) are
	//! purely informational S1 metadata for later inspection, not read by any existing machinery.
	ccHObject* createRegularizedFacetEntity(ccHObject* sourceEntity, const std::vector<CCVector3d>& polygon,
	                                        const CCVector3d& newNormal, double newD,
	                                        const QString& snapKindLabel, double deviationDeg,
	                                        ccHObject* familyLeaderEntity);
	//! R10b/R11e: the existing edge under `root` (its direct children plus its Interactive
	//! subfolder) whose SourceA/BUniqueID metadata matches the PAIR IDENTITY of
	//! {entityA, entityB}, if any -- nullptr otherwise. R11e/B18-Rest: pair identity is
	//! lineage-aware, not exact-UID -- an edge matches `entityA` if its stored SourceA/BUniqueID
	//! equals entityA's OWN current UID OR any ancestor UID in entityA's own
	//! PlaneRelations.TrimSourceChain (ditto entityB), so a pair "F2(A)xF1(B)" is recognized as
	//! already having an edge created against an older generation "AxB" or "F1xB", regardless of
	//! how many re-trim generations lie in between (see lineageUids() in the .cpp). Pick & Trim/
	//! Close Corner only ever create the contact edge once per pair -- repeated re-trims of the
	//! same underlying pair extend it instead (createOrUpdatePairEdge()).
	ccPolyline* findExistingEdgeForPair(ccHObject* root, ccHObject* entityA, ccHObject* entityB) const;
	//! R10b: resolves `targetUid`/`cutterUid` against the live DB tree, reads that current
	//! geometry, trims the target against the cutter's plane (keeping the side of
	//! `targetKeepPoint`), and -- if `trimBoth` -- symmetrically trims the cutter against the
	//! target's ORIGINAL
	//! plane (keeping the side of `cutterKeepPoint`), both computed from the untouched source
	//! geometry (order-independent, see projectPlan.md R10b). On success: creates the
	//! resulting ccFacet(s) as siblings of their source, marks the source(s)
	//! Superseded/invisible (never deleted), and creates the contact edge for the pair if one
	//! doesn't already exist yet (createEdgeEntity(), Interactive subfolder). On any
	//! non-Success TrimStatus (Parallel/WouldVanish/AmbiguousSide): status-line message only,
	//! no scene change at all (atomic -- if "Trim both" is on and either side fails, neither is
	//! applied).
	void performTrim(unsigned targetUid, const CCVector3& targetKeepPoint,
	                 unsigned cutterUid, const CCVector3& cutterKeepPoint, bool trimBoth);

	// --- R11b (B16): "Close Corner" (three-click gesture) ---------------------------------

	//! R11b/V29: one clicked-and-kept surface of an in-progress Close Corner gesture. A
	//! small, separate list rather than generalizing m_anchorEntity/m_hasAnchor to N anchors
	//! (V29 finding, session-handoff.md): Pick Pair/Pick & Trim's existing two-click code is
	//! left completely untouched (lower regression risk on already-validated code, R9a/R10a
	//! precedent for "don't refactor working code"), and m_anchorPoint3D is still reused
	//! as-is for the rubber band's fixed end (always the MOST RECENT anchor, which is
	//! exactly what R11b's spec asks for -- "Gummiband mindestens vom letzten Anker zur
	//! Maus").
	struct CornerAnchor
	{
		unsigned entityUid = 0;
		CCVector3 point3D;
	};
	//! R11b: dispatched from onItemPicked() when m_gesture == CloseCorner, instead of the
	//! two-click Pick Pair/Pick & Trim logic in the rest of that function.
	void handleCloseCornerPick(const ccPickingListener::PickedItem& pickedItem);
	//! R11b: resolves the gesture once all three surfaces are picked (Umsetzungspunkt 3).
	//! Atomic: on any failure (degenerate triple, a trim reporting non-Success), no entity
	//! is created/changed and a status message explains why. On success: builds the (up to
	//! three) trimmed facets, the (up to three) contact edges for pairs that don't already
	//! have one, and the corner point via the existing rebuildCornersFromExistingEdges()
	//! corner stage -- then pushes ONE combined undo entry for the whole operation.
	void performCloseCorner(unsigned firstUid, const CCVector3& firstPoint3D,
	                        unsigned secondUid, const CCVector3& secondPoint3D,
	                        unsigned thirdUid, const CCVector3& thirdPoint3D, bool trimAll);

	//! R11b/R15: anchors collected so far in an in-progress Close Corner gesture (0-3 entries;
	//! stored as UniqueIDs, not raw pointers, so the gesture state itself never owns a
	//! potentially dangling entity pointer across a delete).
	std::vector<CornerAnchor> m_cornerAnchors;

	// --- R16 (Bohrungsmarker): "Mark Hole" (one-click gesture) ----------------------------

	//! R16: dispatched from onItemPicked() when m_gesture == MarkHole, instead of the two-/
	//! three-click logic the other two gestures use. ONE click resolves immediately (P10 spec:
	//! "EIN Klick platziert") -- no anchor state to manage across calls.
	void handleMarkHolePick(const ccPickingListener::PickedItem& pickedItem);
	//! R16: builds the three-entity "Hole NN" group (circle polyline, center point, 20 mm
	//! normal-direction line toward the viewer) under the Holes root (findOrCreateHolesRoot()),
	//! attaches metadata (source facet lineage UID, center, diameter, normal, schema version --
	//! see this .cpp's own doc comment for the exact key list, mirrored into session-handoff.md
	//! for the X0-Schnittstellen-Dokument), and returns the new group (nullptr on failure, e.g.
	//! a degenerate ray/plane intersection). `viewerPosition` is the camera center at the moment
	//! of the click (same local/display coordinate frame as `centerOnPlane`/`facetNormal` --
	//! never toGlobal3d()'d, see RelationEngine::orientNormalTowardViewer()'s doc comment).
	ccHObject* createHoleEntity(ccHObject* sourceFacet, const CCVector3d& centerOnPlane,
	                            const CCVector3d& facetNormal, double diameterMeters,
	                            const CCVector3d& viewerPosition);
	//! R16: the "Holes" group directly under `parent` (found via metadata, like
	//! findOrCreateInteractiveGroup()), created lazily on first use. R17: inserted collapsed
	//! (autoExpandDBTree=false) via attachResultsRoot(), same convention as a trimmed facet.
	ccHObject* findOrCreateHolesRoot(ccHObject* parent);
	//! R16: 1-based running counter for "Hole NN" names/status messages, scoped to one Holes
	//! root (read back from its existing children's count rather than a separate stored
	//! counter -- no additional undo/persistence bookkeeping needed, consistent with how this
	//! class names other auto-numbered groups).
	int nextHoleNumber(ccHObject* holesRoot) const;
	//! R16: builds the closed circle polyline (in the facet's plane, centered on `center`,
	//! `diameterMeters` wide) that represents the hole's outline -- shared by createHoleEntity()
	//! (the placed marker) and the DXF HOLES-layer export (onExportDxfRequested()), so the two
	//! never drift apart. `normal` need not be unit (normalized internally); `segmentCount`
	//! trades polyline density for file size (P10 doesn't specify a count -- a plain circle
	//! approximation is the deliberate choice here, consistent with how ccFacet contours are
	//! already just polylines, not NURBS).
	static std::vector<CCVector3d> buildCirclePolygon(const CCVector3d& center, const CCVector3d& normal,
	                                                  double diameterMeters, int segmentCount = 32);

	// --- S2 (Arbeitskoordinatensystem): "Define frame" (two- or three-click gesture) -----

	//! S2: one clicked-and-resolved surface of an in-progress Define Frame gesture -- unlike
	//! CornerAnchor (Close Corner), this also carries the resolved PlanarSurface (normal/d/
	//! boundary), not just the click point, since finalizeWorkingFrame() needs the floor's
	//! centroid/normal and the wall's normal, not merely a 3D point.
	struct FrameAnchor
	{
		unsigned entityUid = 0;
		QString entityName;
		PlanarSurface surface;
		//! Vertex-average centroid of `surface.boundary` (PlaneRegularizer::
		//! computePolygonAreaAndCentroid()), computed once at pick time -- only the FLOOR anchor's
		//! centroid is actually used (WorkingFrame::build()'s default origin), but computed
		//! uniformly for both anchors for simplicity.
		CCVector3d centroid;
	};
	//! S2: dispatched from onItemPicked() when m_gesture == DefineFrame. Click 1 resolves the
	//! floor facet; click 2 resolves the wall facet and (if non-degenerate) immediately opens
	//! DefineWorkingFrameDialog (modal) -- "Use floor centroid as origin" finalizes right there,
	//! "Pick origin point" instead arms m_frameAwaitingOrigin and waits for click 3 (any click,
	//! projected via RelationEngine::intersectRayWithPlane() onto the FLOOR's plane, same
	//! ray/plane pattern as handleMarkHolePick()'s fallback -- R16-Muster).
	void handleDefineFramePick(const ccPickingListener::PickedItem& pickedItem);
	//! S2: builds the WorkingFrameBasis (WorkingFrame::build(), degenerate case already excluded
	//! by the caller), creates the DB-tree entity (createWorkingFrameEntity()), makes it the
	//! active frame, refreshes the dialog's combo, and ends the gesture (stopInteractiveMode() --
	//! Define Frame is a one-shot gesture, unlike Mark Hole's stay-active convention; see
	//! docs/session-handoff.md "S2 umgesetzt" for the documented reasoning).
	void finalizeWorkingFrame(const QString& name, const CCVector3d& floorNormal, const CCVector3d& floorCentroid,
	                          const QString& floorName, const CCVector3d& wallNormal, const QString& wallName,
	                          const CCVector3d* customOrigin);
	//! S2: creates the "Frame NN" entity under findOrCreateWorkingFramesRoot(), with the basis
	//! (origin/xAxis/yAxis/zAxis) plus informational source-facet names as metadata (see this
	//! .cpp's own doc comment for the exact key list, mirrored into session-handoff.md for the
	//! X0-Schnittstellen-Dokument). Returns nullptr on failure (no root available).
	ccHObject* createWorkingFrameEntity(const QString& name, const WorkingFrameBasis& basis,
	                                    const QString& floorName, const QString& wallName);
	//! S2: the "Working Frames" root, found by metadata (kCollectionTypeWorkingFramesRoot) among
	//! m_app->dbRootObject()'s DIRECT children -- a single, project-wide singleton (unlike the
	//! per-selection-scoped "Plane Relations"/"Holes" roots: a working frame must remain usable
	//! for exporting ANY selection in the project, not just the one it was defined against, see
	//! Roadmap S2 "benanntes Objekt im Projekt"). Read-only counterpart to
	//! findOrCreateWorkingFramesRoot() -- returns nullptr instead of creating it.
	ccHObject* findWorkingFramesRoot() const;
	//! S2: same as findWorkingFramesRoot(), but creates (and attaches at the DB-tree top level)
	//! the root on first use.
	ccHObject* findOrCreateWorkingFramesRoot();
	//! S2: rescans findWorkingFramesRoot() (a no-op if it doesn't exist yet -- combo shows only
	//! "(None)") and pushes the resulting name list + the root's stored active-frame name onto
	//! m_dialog via PlaneRelationsDialog::setWorkingFrameNames(). Called after every frame
	//! create/delete and once from activateForEmbedding()/onComputeRequested() (cheap safety net
	//! for a project that was loaded while this tab was already open, see session-handoff.md "S2
	//! umgesetzt" for the documented limitation).
	void refreshWorkingFrameCombo();
	//! S2: resolves the CURRENTLY SELECTED combo entry (m_dialog->selectedWorkingFrameName()) to
	//! a live WorkingFrameBasis, read fresh from the matching frame entity's metadata under
	//! findWorkingFramesRoot() -- never cached (same "read live state at resolve time" philosophy
	//! as the rest of this class). Returns false (outBasis/outName untouched) if "(None)" is
	//! selected, no dialog exists, no Working Frames root exists, or the selected name is no
	//! longer found among its children (e.g. deleted by another means) -- ALL of these fall back
	//! to today's unchanged, byte-identical export behaviour (Roadmap S2 regression requirement).
	bool resolveActiveWorkingFrame(WorkingFrameBasis& outBasis, QString& outName) const;

	//! R20 (docs/prompts/P22-r20-topologie-persistenz.md): finds (or lazily creates) the
	//! project-wide "SASR Entity Registry" singleton root (EntityIdRegistry.h's
	//! kRegistryRootName/kMetaCollectionType/kCollectionTypeValue) among
	//! m_app->dbRootObject()'s DIRECT children -- same discovery pattern as
	//! findWorkingFramesRoot()/findOrCreateWorkingFramesRoot() above. A pure metadata anchor
	//! (never any children of its own), shared verbatim (same constants) with
	//! SeededPlanePlugin's own identically-named trio so both plugin halves allocate
	//! SASR.EntityId from the SAME counter -- see EntityIdRegistry.h's doc comment for why this
	//! can't be a single shared CC-bound implementation instead.
	ccHObject* findOrCreateEntityIdRegistryRoot();
	//! R20: allocates and returns a fresh, project-wide-unique SASR.EntityId (>= 1; 0 only on
	//! failure, e.g. no m_app). Pure allocation -- does NOT write it onto any entity; most
	//! callers want ensureEntityId() instead.
	int allocateEntityId();
	//! R20: returns `entity`'s existing SASR.EntityId metadata if already present (an entity
	//! from an earlier R20-aware session, or already touched earlier this session), otherwise
	//! allocates a fresh id via allocateEntityId(), writes it onto `entity`, and returns it --
	//! the backfill path for a facet that predates R20 tagging or was never created by this
	//! plugin at all (e.g. loaded from qRANSAC_SD/a foreign source, still a valid
	//! createEdgeEntity()/createTrimmedFacetEntity() participant via PlanarEntityAdapter).
	int ensureEntityId(ccHObject* entity);

	//! S2: anchors collected so far in an in-progress Define Frame gesture (0-2 entries: floor,
	//! then wall).
	std::vector<FrameAnchor> m_frameAnchors;
	//! S2: true once the user chose "Pick origin point" in DefineWorkingFrameDialog -- the NEXT
	//! click (any click, not restricted to a particular entity) resolves the origin via
	//! ray/plane intersection against m_frameAnchors[0]'s floor plane, then finalizes.
	bool m_frameAwaitingOrigin = false;
	//! S2: the name chosen in DefineWorkingFrameDialog, held between click 2 (dialog shown) and
	//! click 3 (origin resolved) when m_frameAwaitingOrigin is true.
	QString m_pendingFrameName;

	// --- R11a (B15): undo for interactive actions -----------------------------------------

	//! R11d (B18): a geometry snapshot of a plugin-owned trim facet taken immediately before
	//! it is DELETED (rather than hidden+Superseded, see supersedeSource()'s doc comment for
	//! the delete-vs-hide rule) -- lets onUndoRequested() recreate it. A new UniqueID after
	//! recreation is unavoidable (ccFacet::Create() assigns one, there is no public setter) --
	//! documented consequence: any OTHER undo entry or edge that still references the old UID
	//! resolves via PlanarEntityAdapter's redirect chain instead (this facet's own
	//! trimSourceChain, once it is chained-from again) or fails closed (R11a's existing
	//! "already gone, skip" path) -- never a dangling-pointer crash.
	struct DeletedSourceSnapshot
	{
		QString name;
		std::vector<CCVector3d> boundary;
		CCVector3d normal;
		double d = 0.0;
		//! R11h: verbatim copy of the deleted facet's full metadata map (ccObject::metaData()),
		//! restored as-is -- replaces R11d's original hand-picked-fields approach (which lost
		//! PlaneRelations.TrimConstraints, added in R11i after this struct existed: a field-by-
		//! field copy silently drops any metadata key nobody thought to list here). Includes
		//! TrimSourceChain, TrimConstraints, TrimSourceUniqueID, etc. automatically.
		QVariantMap metadata;
		//! Where to reattach the recreated facet (its parent's UniqueID at deletion time).
		unsigned parentUid = 0;
		//! R11h/V35 (B23): the UniqueID this snapshot's facet had BEFORE deletion -- lets
		//! rewriteUidEverywhere() find and fix up every OTHER still-pending undo-stack entry
		//! that references it (see that method's doc comment for the leftover-facet bug this
		//! closes) once restoreDeletedFacet() creates the replacement under a new UID.
		unsigned originalUid = 0;
	};

	//! R11e (B18-Rest): a full snapshot (geometry + verbatim metadata) of a contact edge taken
	//! immediately before createOrUpdatePairEdge() REPLACES it (extends its geometry to a union
	//! segment and raises its source-UID metadata to the current entities, see that method's
	//! doc comment) -- lets onUndoRequested() recreate the pre-update edge exactly, including
	//! its old (pre-raise) source metadata. A new UniqueID after recreation is unavoidable,
	//! same reasoning/consequences as DeletedSourceSnapshot.
	struct UpdatedEdgeSnapshot
	{
		QString name;
		CCVector3d start;
		CCVector3d end;
		//! Verbatim copy of the pre-update edge's full metadata map (ccObject::metaData()) --
		//! simpler and more future-proof than re-listing every PlaneRelations.* key by hand.
		QVariantMap metadata;
		//! Where to reattach the recreated edge (its parent's UniqueID at replacement time --
		//! the results root or its Interactive subfolder).
		unsigned parentUid = 0;
		//! R11h/V35 (B23): same purpose as DeletedSourceSnapshot::originalUid, for edges.
		unsigned originalUid = 0;
	};

	//! R11a/V28: one reversible interactive action (Pick & Trim, Pick Pair edge, R11b Close
	//! Corner). Stores UniqueIDs only, never raw pointers -- resolved on demand via
	//! m_app->dbRootObject()->find(uid) at undo time (V28 finding: ccHObject::find() does
	//! exactly this, recursively). Order of the lists doesn't matter for undo (created
	//! entities are removed, superseded sources are restored, deleted sources are recreated,
	//! independently of each other).
	struct UndoEntry
	{
		QString description;
		//! Entities this action created (facets, contact/Pick-Pair edges) -- removed on undo.
		std::vector<unsigned> createdEntityUids;
		//! Entities this action superseded (hidden + Superseded-tagged) -- tag cleared and
		//! visibility unconditionally restored to true on undo (a source was always visible
		//! at the moment it was picked, see R11a spec -- no separate "previous visibility"
		//! bookkeeping needed here, unlike the Hide-checkboxes' merklisten).
		std::vector<unsigned> supersededSourceUids;
		//! R11d: sources this action DELETED (plugin-owned intermediate trim facets, see
		//! supersedeSource()) -- recreated from their geometry snapshot on undo, under a new
		//! UniqueID (see DeletedSourceSnapshot's doc comment).
		std::vector<DeletedSourceSnapshot> deletedSourceSnapshots;
		//! R11e: contact edges this action REPLACED (extended an already-existing edge for the
		//! same pair instead of duplicating it) -- recreated from their snapshot on undo.
		std::vector<UpdatedEdgeSnapshot> updatedEdgeSnapshots;
		//! R11e/B19: the results root this action's corner stage ran under (0 if it didn't run
		//! one, e.g. a Pick Pair edge with no corner recompute) -- onUndoRequested() deletes
		//! every Source=="auto" corner-point entity under this root after reverting everything
		//! else (see onUndoRequested()'s doc comment for why no automatic Update-Corners rerun).
		unsigned cornerRootUid = 0;
	};

	//! R11h (B23): the mirror-image of an UndoEntry -- what it takes to RE-APPLY an action that
	//! was just undone, purely from snapshots (never by recomputing the original trim/edge
	//! geometry, per spec). Built WHILE undoing (onUndoRequested() constructs one alongside
	//! reverting the UndoEntry) and pushed to m_redoStack; onRedoRequested() consumes it and
	//! pushes a fresh UndoEntry back, so Undo/Redo/Undo/... can alternate indefinitely.
	struct RedoEntry
	{
		QString description;
		//! Facets/edges undo REMOVED (they were `createdEntityUids` of the original action) --
		//! snapshotted just before removal so redo can recreate them (reuses
		//! DeletedSourceSnapshot/UpdatedEdgeSnapshot as generic "how to rebuild this entity"
		//! containers, not just for the delete-vs-hide case they were originally named for).
		std::vector<DeletedSourceSnapshot> facetsToRecreate;
		std::vector<UpdatedEdgeSnapshot> edgesToRecreate;
		//! Original sources undo un-hid (via supersededSourceUids) -- redo re-hides + re-tags
		//! them Superseded. Stable UIDs (an "original" is never deleted/recreated), safe to
		//! store directly, no rewriteUidEverywhere() concern.
		std::vector<unsigned> sourcesToResupersede;
		//! Facets/edges undo just RECREATED (from the original UndoEntry's deletedSourceSnapshots/
		//! updatedEdgeSnapshots) -- these are the NEW UIDs restoreDeletedFacet()/
		//! restoreDeletedEdge() returned, captured right when undo created them, so redo can
		//! delete them again by UID without needing any rewrite step.
		std::vector<unsigned> facetsToRedelete;
		std::vector<unsigned> edgesToRedelete;
		//! Mirrors UndoEntry::cornerRootUid, kept only for symmetry/documentation -- redo does
		//! NOT need to re-clear/recompute corners itself (Update Corners recomputes on demand
		//! whenever the user next runs it; redo doesn't recreate corner-point entities any more
		//! than the original action's own undo did).
		unsigned cornerRootUid = 0;
	};

	//! Pushes `entry` and refreshes the Undo button's enabled state.
	void pushUndoEntry(UndoEntry entry);
	//! R11h: pushes `entry` onto the redo stack and refreshes the Redo button's enabled state.
	void pushRedoEntry(RedoEntry entry);
	//! R11h: clears the redo stack (standard undo/redo semantics -- any NEW interactive action
	//! invalidates whatever was undone before it) and refreshes the Redo button's enabled state.
	void clearRedoStack();
	//! R11d (B18): a trimmed `source` is never mutated in place, only ever replaced -- this
	//! decides what happens to the REPLACED entity, and records the reversal into `undoEntry`.
	//! Consolidates performTrim()'s and performCloseCorner()'s previously-duplicated
	//! `supersede` lambdas (R9a precedent no longer applies once a caller must diverge in
	//! behaviour, not just structure -- see session-handoff.md R11d entry).
	//! - `source` is itself a plugin-owned trim facet (has PlaneRelations.TrimSourceUniqueID,
	//!   i.e. it was created by an earlier Pick & Trim/Close Corner run): DELETED outright
	//!   (purgeEntityFromTrackedState() then removeFromDB()) -- a snapshot of its geometry/
	//!   chain is pushed to `undoEntry.deletedSourceSnapshots` first, so undo can recreate it.
	//!   Otherwise every repeated re-trim of the same original surface would leave one more
	//!   stale intermediate facet generation in the tree forever (B18).
	//! - `source` is an "original" (a ccPlane, or a foreign ccFacet the plugin never created --
	//!   no TrimSourceUniqueID metadata): hidden (composite-aware, collectVisibilityRelevantNodes())
	//!   and tagged Superseded, never deleted (R10b Punkt 5 -- non-destructive to entities this
	//!   plugin doesn't own). Its UID is pushed to `undoEntry.supersededSourceUids`.
	void supersedeSource(ccHObject* source, UndoEntry& undoEntry);
	//! R11d: recreates a deleted plugin-owned trim facet from `snapshot` (new ccFacet, new
	//! UniqueID -- see DeletedSourceSnapshot's doc comment), reattached under the DB-tree
	//! object with UniqueID `snapshot.parentUid` if it still exists, else under the DB root
	//! (R11a "already gone" precedent -- never a crash, just a less precise reattachment
	//! point). Returns nullptr (nothing created) if `snapshot` lacks a usable boundary.
	ccHObject* restoreDeletedFacet(const DeletedSourceSnapshot& snapshot);
	//! R11e (B18-Rest): creates the contact edge for the pair (entityA,entityB) under `root`
	//! (Interactive subfolder) if none exists yet (lineage-aware, see
	//! findExistingEdgeForPair()) -- OR, if one already does, REPLACES it: snapshots its
	//! current geometry+metadata into `undoEntry.updatedEdgeSnapshots`, deletes it
	//! (purgeEntityFromTrackedState() then removeFromDB()), and creates a new edge whose
	//! SourceA/BUniqueID metadata is raised to `entityA`/`entityB`'s CURRENT UIDs (prevents
	//! ever-growing redirect chains -- the edge always points directly at whichever facet
	//! currently carries the geometry). Either way the new/only edge's UID is appended to
	//! `undoEntry.createdEntityUids`.
	//! R11m (B25): the new geometry is `contactCandidates` alone (this call's own, CURRENT
	//! contact segment) -- no longer unioned with the OLD edge's own (possibly stale, wider)
	//! segment. That union was B25's root cause: it made every pair edge grow-only forever, even
	//! once the underlying facet had since been trimmed smaller by a later, unrelated operation.
	//! R11i (B21/V34): `hardClampPoint`, when given (Close Corner's own corner point, never set
	//! by performTrim()), is a HARD boundary on this pair's line rather than one more min/max
	//! candidate -- an old edge segment that reaches past it (on its own side) is clamped there
	//! instead of silently extending the new segment beyond it; if the whole old segment lies
	//! beyond it, it is left untouched entirely (status message, no replacement) rather than
	//! shortened. See createOrUpdatePairEdge()'s own body comment for a concrete example.
	//! R11m: returns the pair's edge as it stands after the call -- the freshly (re)created one,
	//! the untouched existing one (skipReplacementEntirely case), or nullptr if none exists
	//! (deleted-only, or nothing to create). Callers use this to exclude the pair they just
	//! handled explicitly from maintainAffectedEdges()'s own sweep.
	ccPolyline* createOrUpdatePairEdge(ccHObject* root, ccHObject* interactiveGroup, ccHObject* entityA,
	                                  const PlanarSurface& surfaceA, ccHObject* entityB, const PlanarSurface& surfaceB,
	                                  std::vector<CCVector3d> contactCandidates, const RelationParams& params,
	                                  UndoEntry& undoEntry, const CCVector3d* hardClampPoint = nullptr);
	//! R11m (B25): re-derives every OTHER "InteractiveEdge" under `root` (root's own direct
	//! children plus its Interactive subfolder) whose lineage touches `commonParent`'s subtree,
	//! from CURRENT geometry -- catches a pair edge whose own facet was shrunk by an operation
	//! that didn't directly touch THIS pair (so createOrUpdatePairEdge() never revisited it).
	//! `skipEdgeUids` excludes the edge(s) the CALLER already just (re)created explicitly this
	//! same run (re-deriving them again here would be redundant, not wrong). For each remaining
	//! candidate: resolves both sides' CURRENT live entity (PlanarEntityAdapter::collect() +
	//! collectSupersessionRedirects() over `commonParent`, same mechanism
	//! rebuildCornersFromExistingEdges() uses) -- unresolvable on either side (item 3: a
	//! non-facet-lineage interactive edge, e.g. a plain Pick Pair edge between two never-
	//! retrimmed sources) leaves the edge untouched. Resolvable: recomputes the pair's real
	//! contact via RelationEngine::computePairRelation() on the two CURRENT PlanarSurfaces (the
	//! strict, gated M1 clip -- deliberately not the forced/union semantics
	//! createOrUpdatePairEdge() itself uses for a freshly-clicked trim, since there's no user
	//! click to anchor a "confirmed contact" story here; the current real geometry is the only
	//! available truth). No real contact left: the edge is DELETED (snapshotted for undo first),
	//! never merely hidden (B25/projectPlan.md invariant). Real contact still exists: the edge is
	//! replaced with the recomputed segment, same UpdatedEdgeSnapshot/createdEntityUids undo
	//! coverage as createOrUpdatePairEdge().
	//! Returns how many other edges were refreshed (rebuilt or deleted) -- purely informational,
	//! callers may fold it into their own final status message.
	struct MaintainEdgesResult
	{
		int maintainedCount = 0;
		bool guardTripped = false;
		QString guardMessage;
	};
	MaintainEdgesResult maintainAffectedEdges(ccHObject* root, ccHObject* commonParent,
	                                         const std::vector<unsigned>& skipEdgeUids,
	                                         const RelationParams& params, UndoEntry& undoEntry);
	//! R11e: recreates a replaced contact edge from `snapshot` (new ccPolyline, new UniqueID --
	//! same reasoning/consequences as restoreDeletedFacet()), reattached under the DB-tree
	//! object with UniqueID `snapshot.parentUid` if it still exists, else under the DB root.
	//! Returns nullptr (nothing created) if `snapshot` has degenerate (coincident) endpoints.
	ccHObject* restoreDeletedEdge(const UpdatedEdgeSnapshot& snapshot);
	//! R11h: builds a DeletedSourceSnapshot from a LIVE facet (not necessarily one about to be
	//! deleted -- also used by onRedoRequested() to snapshot a facet it's about to re-delete).
	//! Factored out of supersedeSource()'s delete branch. Returns false (snapshot untouched) if
	//! `facet` isn't a facet with a readable boundary.
	bool buildFacetSnapshot(ccHObject* facet, DeletedSourceSnapshot& outSnapshot) const;
	//! R11h: builds an UpdatedEdgeSnapshot from a LIVE edge. Factored out of
	//! createOrUpdatePairEdge()'s replace branch. Returns false if `edge` has fewer than 2
	//! vertices.
	bool buildEdgeSnapshot(ccPolyline* edge, UpdatedEdgeSnapshot& outSnapshot) const;
	//! R11h/V35 (B23): when restoreDeletedFacet()/restoreDeletedEdge() recreates an entity under
	//! a NEW UniqueID, any OTHER still-pending stack entry (an older action, not yet undone/
	//! redone, sitting deeper in m_undoStack or m_redoStack) that still references `oldUid` in
	//! its own createdEntityUids/facetsToRedelete/edgesToRedelete would otherwise fail to find
	//! it on its own turn (V35 root cause of B23: a Pick & Trim's own undo entry could no longer
	//! find/remove the facet it created, because a LATER Close Corner run had since superseded+
	//! deleted that facet, and the Close Corner's own undo -- which runs FIRST, LIFO -- had
	//! already recreated it under a new UID by the time the Trim's undo got its turn). Rewrites
	//! every occurrence of `oldUid` to `newUid` in both stacks. No-op if `oldUid == newUid` or
	//! `oldUid == 0`.
	void rewriteUidEverywhere(unsigned oldUid, unsigned newUid);
	//! R11a Punkt 3: enabled iff the stack is non-empty AND no gesture is currently in
	//! progress (m_hasAnchor) -- called after every push/pop and every m_hasAnchor change.
	void updateUndoButtonState();
	//! R11h: same idea as updateUndoButtonState(), for the Redo button/m_redoStack.
	void updateRedoButtonState();
public:
	//! R10h/V26/R15-derived: before an entity is actually removed (by undo, supersede, edge
	//! refresh, or any future caller), purges every plugin-visible holder that refers to that
	//! entity or one of its descendants -- hide bookkeeping, current gesture state, and any
	//! selection/highlight state the plugin can actively clear. MUST be called before EVERY
	//! plugin-initiated entity removal; new holders introduced later must register here first.
	//! B31: public (was private) -- since the plugin merge the invariant above is effectively
	//! plugin-WIDE, and the one sanctioned external caller is the qSemiAutoReconPlugin wrapper,
	//! which forwards SeededPlanePlugin's own pre-removal announcements here (coupling lives in
	//! the wrapper only; this class itself stays source-agnostic). Unknown entities are a no-op.
	struct TrackedStatePurgeResult
	{
		bool selectionCleared = false;
		bool highlightCleared = false;
		bool slotsCleared = false;
		bool gestureAborted = false;
	};
	TrackedStatePurgeResult purgeEntityFromTrackedState(unsigned entityUid, ccHObject* entity);

private:
	//! R11f/V32/B20: whether `entity` is still a live member of the DB tree (found under
	//! `m_app->dbRootObject()` by pointer AND UniqueID) -- `m_anchorEntity` remains a raw
	//! pointer with no lifetime tracking beyond `purgeEntityFromTrackedState()` (which only
	//! runs on removals THIS plugin itself performs); anything else that removes an anchored
	//! entity out from under an in-progress gesture (manual DB-tree deletion, a future code
	//! path this class doesn't yet know about) would otherwise leave a dangling pointer that
	//! crashes on the next click-2 dereference. Called defensively at every gesture-resolve
	//! point that dereferences a previously-picked anchor, never at pick time itself (the
	//! just-picked entity came straight from the picking hub, always valid).
	bool isEntityAlive(ccHObject* entity) const;

	//! R11a: LIFO stack of reversible interactive actions. Unbounded depth (entries are a
	//! handful of unsigned ints each) -- cleared on dialog close (onDialogClosingWhileActive()).
	std::vector<UndoEntry> m_undoStack;
	//! R11h: LIFO stack of undone actions, ready to be re-applied. Cleared whenever a NEW
	//! interactive action is pushed onto m_undoStack (standard undo/redo semantics -- see
	//! pushUndoEntry()) and on dialog close, same lifecycle as m_undoStack.
	std::vector<RedoEntry> m_redoStack;
	bool m_b27TraceEnabled = false;
	QString m_b27TracePath;

	//! R8: lowest common ancestor of `entities` in the DB tree (walks each entity's
	//! getParent() chain up to the DB root and intersects them from the root side).
	//! Falls back to m_app->dbRootObject() if `entities` is empty or shares no ancestor.
	ccHObject* findCommonAncestor(const std::vector<ccHObject*>& entities) const;
	//! R8: the direct child of `parent` carrying PlaneRelations.CollectionType ==
	//! "RelationResults" (our own results root), if any -- looked up by metadata, never by
	//! a cached pointer, so roots under other parents are never touched.
	ccHObject* findExistingResultsRoot(ccHObject* parent) const;
	//! R8: attaches `root` to the DB under `parent` (child of `parent` if it isn't the DB
	//! root, else a plain top-level entity -- unchanged behaviour for the "everything under
	//! DB root" case), see the ccDBRoot::addElement() finding in projectPlan.md Abschnitt 3.
	//! R17: `autoExpand` forwards to ccMainAppInterface::addToDB()'s own autoExpandDBTree
	//! parameter (default true, unchanged behaviour for result-group/edge roots). Callers that
	//! attach a ccFacet (a composite with a contour polyline + polygon mesh child the user never
	//! needs to select directly) pass false so the facet itself doesn't appear pre-expanded in
	//! the DB tree.
	void attachResultsRoot(ccHObject* root, ccHObject* parent, bool autoExpand = true);
	//! R9d: the "Interactive" child of `root` (found via metadata, not name), created
	//! lazily on first use. Keeps interactively created edges out of the "auto" replace
	//! sweep in computeAndBuildResults() (which only removes direct children of `root`
	//! tagged PlaneRelations.Source=="auto").
	ccHObject* findOrCreateInteractiveGroup(ccHObject* root);

	//! R9k/B9: central post-mutation refresh, called at the end of computeAndBuildResults()
	//! and rebuildCornersFromExistingEdges() regardless of whether the results root was newly
	//! created or reused. V11 finding (session-handoff.md): only the isNewRoot path's
	//! attachResultsRoot()->addToDB() ever redrew before this -- root reuse (every "Compute
	//! Relations" after the first, and "Update Corners" always) added/removed children via
	//! addChild()/removeFromDB() without an equivalent redraw, so new geometry sat in the DB
	//! tree unseen until an unrelated viewport change (zoom etc.) forced a repaint. Uses
	//! m_app->redrawAll(false) (V12: the pattern already used by hideObstructingClouds()/
	//! restoreObstructingClouds()/hidePlanarCandidates()/restorePlanarCandidates() in this same
	//! class for exactly this kind of programmatic-change refresh).
	void refreshResultsView() const;

	// --- R9: interactive click-move-click mode ------------------------------------------
	//
	// Uses ccPickingHub (POINT_OR_TRIANGLE_PICKING, exclusive) rather than a manual
	// press/drag/release discrimination: ccGLWindowInterface's own click handling only fires
	// a pick on a genuine click (its internal "did the mouse move" check gates picking),
	// so a rotation drag never reaches onItemPicked() -- see projectPlan.md Abschnitt 3
	// (F6-F10 facts) for the verified mechanism. Only INTERACT_SIG_MOUSE_MOVED is added on
	// top of the current interaction mode, for the rubber-band overlay between clicks.

	//! R10b/R11b: `gesture` selects which action click 2 (Pick Pair/Pick & Trim) or click 3
	//! (R11b Close Corner) resolves into -- everything else (anchor(s), highlight,
	//! rubber-band, ESC ladder, picking-hub listener) is the single shared state machine
	//! (V13: verified structure, no duplicated picking/overlay logic per mode; R11b/V29
	//! extends the same finding to a third, three-click gesture -- see
	//! session-handoff.md V29 for the "why a parallel m_cornerAnchors list, not a
	//! generalized N-anchor list" decision).
	void startInteractiveMode(InteractiveGesture gesture);
	//! Full teardown: restores the interaction mode, removes the picking-hub listener and
	//! the event filter. Also clears any pending gesture first (see cancelCurrentGesture()).
	void stopInteractiveMode();
	//! Clears an in-progress anchor (highlight/3D point/overlay), if any. The mode itself
	//! stays active -- used for ESC/button-click "stage 1" (see AGENTS.md T17) and as the
	//! first step of stopInteractiveMode().
	void cancelCurrentGesture();
	void setAnchor(ccHObject* entity, const CCVector3& point3D);
	void updateOverlay(int cursorX, int cursorY);
	void showOverlay(bool visible);

	//! R16: hover handler for the "Mark Hole" mode's cursor-ring preview -- separate from
	//! updateOverlay()/showOverlay() (Pick & Trim/Close Corner's anchor-to-cursor rubber band),
	//! since Mark Hole has no anchor at all, just a ring that follows the cursor whenever it
	//! hovers a planar surface. Applies the Zeit-Gate (m_holeRingPreviewThrottle) and picks via
	//! `ccPickingHub`'s already-active listener is NOT reused here -- picking every hover event
	//! would cost a full triangle pick per mouse-move; this uses the exact same cheap
	//! `pointPicking()`-only approach `SeededPlanePlugin::updateSeedPreview()` established (T4b),
	//! by picking on the CURRENTLY HOVERED entity only if one was already resolved this
	//! interactive session, i.e. reprojecting the last plane -- see .cpp for the exact,
	//! documented tradeoff chosen.
	void updateHoleRingPreview(int cursorX, int cursorY);
	//! R16: shows/builds (visible=true) or hides+destroys (visible=false) the ring preview
	//! overlay -- same create-on-show/destroy-on-hide lifecycle as showOverlay() above.
	void showHoleRingPreview(bool visible);

	//! R9e/R9j: every ccPointCloud in the DB tree that could occlude a plane pick, EXCEPT
	//! this plugin's own results (a whole "PlaneRelations.CollectionType==RelationResults"
	//! subtree is skipped, not just individually-tagged nodes -- see R9j Befund). R9e's
	//! original "only ancestor clouds of the current selection" heuristic missed sibling
	//! clouds in practice; superseded by this DB-tree-wide scan.
	std::vector<ccHObject*> collectObstructingClouds() const;
	//! R9e: hides collectObstructingClouds(), remembering each cloud's prior visibility.
	//! No-op if clouds are already hidden (avoids clobbering the remembered state on a
	//! spurious repeat toggle).
	void hideObstructingClouds();
	//! R9e: restores exactly the visibility state hideObstructingClouds() captured, then
	//! clears it. No-op if nothing is currently hidden.
	void restoreObstructingClouds();

	//! R9g: the currently selected planar candidates themselves (ccPlane/ccFacet) -- distinct
	//! entities from collectObstructingClouds()'s ancestor point clouds, so the two "Hide"
	//! checkboxes' remembered-state lists can never clash (see session-handoff.md Befunde).
	std::vector<ccHObject*> collectPlanarCandidates() const;
	//! R9g: hides collectPlanarCandidates(), remembering each entity's prior visibility.
	//! No-op if planes are already hidden (mirrors hideObstructingClouds()).
	void hidePlanarCandidates();
	//! R9g: restores exactly the visibility state hidePlanarCandidates() captured, then clears
	//! it. No-op if nothing is currently hidden.
	void restorePlanarCandidates();

	bool m_interactiveModeActive;
	InteractiveGesture m_gesture;
	ccGLWindowInterface* m_interactiveWindow;
	ccGLWindowInterface::INTERACTION_FLAGS m_previousInteractionMode;
	QPointer<QWidget> m_escapeFilterWidget;

	bool m_hasAnchor;
	ccHObject* m_anchorEntity;
	CCVector3 m_anchorPoint3D;

	//! 2D-mode overlay entities (window-local, addToOwnDB/removeFromOwnDB -- see
	//! ccTracePolylineTool pattern in projectPlan.md Abschnitt 3 F6-F10 facts).
	ccPointCloud* m_rubberBandVertices;
	ccPolyline* m_rubberBand;
	ccPointCloud* m_anchorMarkerVertices;
	ccPolyline* m_anchorMarker;

	//! R16: "Mark Hole" cursor-ring preview -- a separate 2D-mode overlay entity (window-local,
	//! same addToOwnDB()/setEnabled()/setGLTransformation() pattern AGENTS.md's Hover-Vorschau-
	//! Fakten prescribe), never reused as/from m_rubberBand/m_anchorMarker (those two are Pick &
	//! Trim/Close Corner's own two-anchor overlay, a different shape/lifecycle). Built once,
	//! shown/hidden and repositioned per hover event; its vertex COUNT is fixed
	//! (kHoleRingSegmentCount) but its RADIUS follows the dialog's live "Hole diameter" spinbox
	//! value every update (see updateHoleRingPreview()).
	ccPointCloud* m_holeRingVertices;
	ccPolyline* m_holeRingPreview;
	//! R16: Zeit-Gate (AGENTS.md Hover-Vorschau-Fakten, 30 ms precedent) -- this is the FIRST
	//! hover path in Reiter 2 (Trim & Relations), so the gate is built in from the start rather
	//! than retrofitted after a reported lag (T4b's own documented lesson).
	QElapsedTimer m_holeRingPreviewThrottle;

	//! R9e: clouds currently hidden via the "Hide point clouds" checkbox, with their
	//! visibility state as it was right before hiding (restored verbatim on uncheck/
	//! mode end -- see restoreObstructingClouds()).
	std::vector<std::pair<ccHObject*, bool>> m_hiddenCloudsPreviousVisibility;

	//! R10g/B14: one hidden node from "Hide planes". `node` is the actual object whose
	//! visibility was toggled -- for a ccFacet candidate this is more than the facet object
	//! itself (see qPlaneRelations.cpp's collectVisibilityRelevantNodes() doc comment: a
	//! facet's contour polyline and polygon mesh are separately-drawn grandchildren with
	//! their own independent visibility, not covered by setVisible() on the facet). `guard`
	//! is always the top-level candidate entity (itself for a plane, the facet for its
	//! contour/mesh) -- restorePlanarCandidates() checks ITS Superseded metadata, since a
	//! trim result's mesh/contour children never carry that metadata themselves.
	struct HiddenPlaneEntry
	{
		ccHObject* node = nullptr;
		bool previousVisibility = false;
		ccHObject* guard = nullptr;
	};
	//! R9g: same purpose as m_hiddenCloudsPreviousVisibility, but for the planar candidates
	//! themselves ("Hide planes" checkbox) -- a separate list, see collectPlanarCandidates().
	std::vector<HiddenPlaneEntry> m_hiddenPlanesPreviousVisibility;

	QAction* m_action;
	PlaneRelationsDialog* m_dialog;
	//! The most recently created results root, if any. R8: comfort cache only -- replacement
	//! decisions are made via findExistingResultsRoot(), never via this pointer directly.
	ccHObject* m_resultsRoot;
};
