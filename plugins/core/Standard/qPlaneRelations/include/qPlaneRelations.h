#pragma once

#include "PlanarEntityAdapter.h"
#include "RelationEngine.h"

#include <ccGLWindowInterface.h>
#include <ccPickingListener.h>
#include <ccStdPluginInterface.h>

#include <QAction>
#include <QPointer>
#include <QStringList>

#include <utility>
#include <vector>

class ccHObject;
class ccPointCloud;
class ccPolyline;
class PlaneRelationsDialog;

//! Computes pairwise relations (intersection edges, angles, parallel distances) between
//! planar entities, independently of the plugin that produced them (source-agnostic:
//! geometry is the contract, metadata is enrichment only).
class qPlaneRelations : public QObject, public ccStdPluginInterface, public ccPickingListener
{
	Q_OBJECT
	Q_INTERFACES( ccPluginInterface ccStdPluginInterface )
	Q_PLUGIN_METADATA( IID "cccorp.cloudcompare.plugin.qPlaneRelations" FILE "../info.json" )

public:
	explicit qPlaneRelations(QObject* parent = nullptr);
	~qPlaneRelations() override = default;

	void onNewSelection(const ccHObject::Container& selectedEntities) override;
	QList<QAction*> getActions() override;

	//! R9: catches Escape on the interactive mode's GL widget (installed/removed alongside
	//! the mode itself -- see AGENTS.md T17 ESC-ladder fact).
	bool eventFilter(QObject* watched, QEvent* event) override;

	//! R9 (ccPickingListener): fired by ccPickingHub on every genuine click while the mode's
	//! picking is enabled -- the window's own click-vs-drag discrimination (F6-F10 facts,
	//! projectPlan.md Abschnitt 3) means this is never called for a rotation drag.
	void onItemPicked(const ccPickingListener::PickedItem& pickedItem) override;

protected slots:
	void onComputeRequested();

	//! R9: two-stage semantics (see PlaneRelationsDialog::pickPairButtonClicked doc comment
	//! and AGENTS.md T17): no mode active -> start it; mode active with an anchor set ->
	//! cancel just the current gesture; mode active without an anchor -> exit the mode. R10b:
	//! if Pick & Trim is currently active instead, switches modes (full teardown, then start
	//! Pick Pair fresh) rather than acting on Pick & Trim's gesture state.
	void onPickPairButtonClicked();
	//! R10b: same two-stage semantics as onPickPairButtonClicked(), for "Pick & Trim". Switches
	//! away from Pick Pair if that is currently active instead.
	void onPickTrimButtonClicked();
	//! R11b (B16): same two-stage semantics, for "Close Corner" (three clicks instead of
	//! two -- see handleCloseCornerPick()). Switches away from Pick Pair/Pick & Trim if
	//! either is currently active instead.
	void onCloseCornerButtonClicked();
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

private:
	//! R10b/R11b: which of the three interactive gestures is active while
	//! m_interactiveModeActive is true (V13: single shared mode/anchor/overlay state
	//! machine, not a separate parallel member set per gesture). Declared first in the
	//! private section so every member declaration below it (which uses this type as a
	//! parameter, e.g. startInteractiveMode()) can see it -- unlike member function BODIES,
	//! plain member declarations don't get the "complete-class" deferred-lookup treatment.
	enum class InteractiveGesture
	{
		PickPair,
		PickTrim,
		//! R11b (B16): three-click "Close Corner" -- see m_cornerAnchors.
		CloseCorner
	};

	void doAction();
	//! Collects the current selection, runs the RelationEngine and (re-)builds the
	//! "Plane Relations" results (Replace-Semantik: the previous run's "auto" entities are
	//! replaced; interactive edges are read as additional corner-detection input, see R9h).
	void computeAndBuildResults(const RelationParams& params);
	//! R9h: "Update Corners" button implementation -- resolves ALL of `root`'s existing edges
	//! (its own direct auto edges plus its Interactive subfolder's edges, via
	//! collectResolvedEdgeRelations()) against `collected`, runs computeCornerPoints() on that
	//! set, and replaces only the "auto" corner-point entities under `root`. Never creates or
	//! mutates an edge. Returns the new corner count.
	int rebuildCornersFromExistingEdges(ccHObject* root, const std::vector<PlanarEntityAdapter::CollectedEntity>& collected,
	                                    const std::unordered_map<unsigned, unsigned>& supersessionRedirects,
	                                    const RelationParams& params, QStringList* skippedEdgeNames) const;
	//! R9h: resolves every `ccPolyline` child of `group` into a corner-detection-ready
	//! PlaneRelation (via resolveEdgeRelation()), appending to `outRelations`. Unresolvable
	//! edges are skipped and (if `skippedEdgeNames` is non-null) recorded by name for a status
	//! hint. Shared by rebuildCornersFromExistingEdges() (Update Corners) and
	//! computeAndBuildResults() (reads back the Interactive subfolder only, to build the
	//! exclude-pairs set and feed the corner step -- see R9h).
	void collectResolvedEdgeRelations(ccHObject* group, const std::vector<PlanarEntityAdapter::CollectedEntity>& collected,
	                                  const std::unordered_map<unsigned, unsigned>& supersessionRedirects,
	                                  std::vector<PlaneRelation>& outRelations, QStringList* skippedEdgeNames) const;
	//! R9h: reconstructs a corner-detection-ready PlaneRelation from an existing edge entity
	//! (auto or interactive), resolving its two source planes by unique ID (not name -- see V7)
	//! against `collected`, and reading edgeStart/edgeEnd directly off the polyline's own
	//! geometry (not recomputed). Returns false (leaving `outRelation` untouched) if the edge
	//! predates the SourceA/BUniqueID metadata (legacy edge) or references a plane outside
	//! `collected` AND unreachable via `supersessionRedirects` (R10f/B13: a source that Pick &
	//! Trim has since superseded is redirected, iteratively/chained, to the current facet that
	//! replaced it, bounded by kMaxSupersessionRedirectDepth to rule out any (in practice
	//! impossible, since a facet's own UniqueID is assigned after -- and can't equal -- the
	//! source it replaces) redirect cycle).
	bool resolveEdgeRelation(ccPolyline* edge, const std::vector<PlanarEntityAdapter::CollectedEntity>& collected,
	                         const std::unordered_map<unsigned, unsigned>& supersessionRedirects,
	                         PlaneRelation& outRelation) const;
	//! R9h: read-only counterpart to findOrCreateInteractiveGroup() -- returns nullptr instead
	//! of creating the subfolder if it doesn't exist yet.
	ccHObject* findInteractiveGroup(ccHObject* root) const;
	ccPolyline* createEdgeEntity(const PlaneRelation& relation, ccHObject* entityA,
	                             ccHObject* entityB, bool interactive = false) const;
	ccPointCloud* createCornerEntity(const CornerPoint& corner, const QString& nameA,
	                                 const QString& nameB, const QString& nameC) const;

	//! R10b: builds a ccFacet from a trimConvexPolygon() result polygon (Plan A, R10-V0),
	//! named "<source> (trimmed)", attached as a SIBLING of `sourceEntity` (same parent, not
	//! under the results root -- unlike edges/corners). Returns nullptr (nothing attached) on
	//! failure. Does not touch `sourceEntity` itself (see supersedeEntity()).
	ccHObject* createTrimmedFacetEntity(ccHObject* sourceEntity, const PlanarSurface& sourceSurface,
	                                    const std::vector<CCVector3d>& polygon, ccHObject* cutterEntity,
	                                    const CCVector3d& keepPoint);
	//! R10b: whether `root` (its direct children plus its Interactive subfolder) already has
	//! an edge whose SourceA/BUniqueID metadata match {uidA, uidB} in either order -- Pick &
	//! Trim only ever creates the contact edge once per pair.
	bool hasExistingEdgeForPair(ccHObject* root, unsigned uidA, unsigned uidB) const;
	//! R10b: reads `targetEntity`/`cutterEntity`'s current geometry, trims `targetEntity`
	//! against `cutterEntity`'s plane (keeping the side of `targetKeepPoint`), and -- if
	//! `trimBoth` -- symmetrically trims `cutterEntity` against `targetEntity`'s ORIGINAL
	//! plane (keeping the side of `cutterKeepPoint`), both computed from the untouched source
	//! geometry (order-independent, see projectPlan.md R10b). On success: creates the
	//! resulting ccFacet(s) as siblings of their source, marks the source(s)
	//! Superseded/invisible (never deleted), and creates the contact edge for the pair if one
	//! doesn't already exist yet (createEdgeEntity(), Interactive subfolder). On any
	//! non-Success TrimStatus (Parallel/WouldVanish/AmbiguousSide): status-line message only,
	//! no scene change at all (atomic -- if "Trim both" is on and either side fails, neither is
	//! applied).
	void performTrim(ccHObject* targetEntity, const CCVector3& targetKeepPoint,
	                 ccHObject* cutterEntity, const CCVector3& cutterKeepPoint, bool trimBoth);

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
		ccHObject* entity = nullptr;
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
	void performCloseCorner(const CornerAnchor& first, const CornerAnchor& second,
	                        const CornerAnchor& third, bool trimAll);

	//! R11b: anchors collected so far in an in-progress Close Corner gesture (0-3 entries;
	//! resolved and cleared again once the third click completes the gesture).
	std::vector<CornerAnchor> m_cornerAnchors;

	// --- R11a (B15): undo for interactive actions -----------------------------------------

	//! R11a/V28: one reversible interactive action (Pick & Trim, Pick Pair edge, R11b Close
	//! Corner). Stores UniqueIDs only, never raw pointers -- resolved on demand via
	//! m_app->dbRootObject()->find(uid) at undo time (V28 finding: ccHObject::find() does
	//! exactly this, recursively). Order of the two lists doesn't matter for undo (created
	//! entities are removed, superseded sources are restored, independently of each other).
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
	};
	//! Pushes `entry` and refreshes the Undo button's enabled state.
	void pushUndoEntry(UndoEntry entry);
	//! R11a Punkt 3: enabled iff the stack is non-empty AND no gesture is currently in
	//! progress (m_hasAnchor) -- called after every push/pop and every m_hasAnchor change.
	void updateUndoButtonState();
	//! R10h/V26-derived: before an entity is actually removed (by undo, or any future caller),
	//! purges every raw ccHObject* this class holds that refers to `entity` or one of its
	//! descendants -- m_hiddenPlanesPreviousVisibility (node AND guard fields),
	//! m_hiddenCloudsPreviousVisibility, and (defensively; see R11a spec Punkt 2a) the current
	//! anchor/corner-anchor state. Without this, a later restore/highlight call would
	//! dereference a dangling pointer.
	void purgeEntityFromTrackedState(ccHObject* entity);

	//! R11a: LIFO stack of reversible interactive actions. Unbounded depth (entries are a
	//! handful of unsigned ints each) -- cleared on dialog close (onDialogClosingWhileActive()).
	std::vector<UndoEntry> m_undoStack;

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
	void attachResultsRoot(ccHObject* root, ccHObject* parent);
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
