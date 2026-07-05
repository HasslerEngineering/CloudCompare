#include "../include/qPlaneRelations.h"
#include "../include/PlanarEntityAdapter.h"
#include "../include/PlaneRelationsDialog.h"

#include <ccColorTypes.h>
#include <ccHObject.h>
#include <ccLog.h>
#include <ccMainAppInterface.h>
#include <ccPickingHub.h>
#include <ccPointCloud.h>
#include <ccPolyline.h>

#include <QKeyEvent>
#include <QMainWindow>
#include <QVariantMap>

#include <algorithm>

namespace
{
	constexpr int kPlaneRelationsMetadataSchemaVersion = 1;

	// Edge metadata (Abschnitt 4 des Plans: "PlaneRelations.*" auf jeder Kanten-Polyline).
	const char* kMetaSchemaVersion = "PlaneRelations.SchemaVersion";
	const char* kMetaType = "PlaneRelations.Type";
	const char* kMetaAngleDeg = "PlaneRelations.AngleDeg";
	const char* kMetaOrthogonal = "PlaneRelations.Orthogonal";
	const char* kMetaLength = "PlaneRelations.Length";
	const char* kMetaSourceA = "PlaneRelations.SourceA";
	const char* kMetaSourceB = "PlaneRelations.SourceB";
	// R9h/V7: unique IDs (ccObject::getUniqueID(), stable within a session) alongside the
	// display names above -- names can collide, uniqueIDs can't. Used to resolve an existing
	// edge's two source planes against the CURRENT collection (Update Corners, the Compute
	// Relations union step). Edges created before this task have neither key (legacy, skipped
	// with a status hint rather than migrated -- see projectPlan.md R9h).
	const char* kMetaSourceAUniqueId = "PlaneRelations.SourceAUniqueID";
	const char* kMetaSourceBUniqueId = "PlaneRelations.SourceBUniqueID";
	const char* kMetaDirX = "PlaneRelations.DirX";
	const char* kMetaDirY = "PlaneRelations.DirY";
	const char* kMetaDirZ = "PlaneRelations.DirZ";
	// R6: edge extension metadata.
	const char* kMetaExtended = "PlaneRelations.Extended";
	const char* kMetaClippedLength = "PlaneRelations.ClippedLength";
	// R9: interactive (forced) edge metadata.
	const char* kMetaForced = "PlaneRelations.Forced";
	// R9d: distinguishes auto (Compute Relations) from interactive (Pick Pair) results,
	// independently of the .Type string above -- the replace-protection gate reads this.
	const char* kMetaSource = "PlaneRelations.Source";
	const char* kSourceAuto = "auto";
	const char* kSourceInteractive = "interactive";

	// Corner-point metadata (R6).
	const char* kMetaSourceC = "PlaneRelations.SourceC";
	const char* kMetaEdgeCount = "PlaneRelations.EdgeCount";

	// Results-Root metadata.
	const char* kMetaCollectionType = "PlaneRelations.CollectionType";
	const char* kMetaSourcePlugin = "PlaneRelations.SourcePlugin";
	const char* kMetaEntityCount = "PlaneRelations.EntityCount";
	const char* kMetaPairCount = "PlaneRelations.PairCount";
	const char* kMetaCornerCount = "PlaneRelations.CornerCount";
	// R9d: the "Interactive" subfolder under a results root is found by this marker (not
	// by name), same pattern as findExistingResultsRoot()'s use of kMetaCollectionType.
	const char* kCollectionTypeInteractiveGroup = "InteractiveGroup";
	const char* kInteractiveGroupName = "Interactive";

	//! R6: corner points must stand out clearly against edges/source geometry.
	constexpr unsigned kCornerPointSize = 8;
	const ccColor::Rgb kCornerColor = ccColor::Rgb(255, 0, 255); // magenta

	CCVector3 toCCVector3(const CCVector3d& v)
	{
		return CCVector3(static_cast<PointCoordinateType>(v.x),
		                 static_cast<PointCoordinateType>(v.y),
		                 static_cast<PointCoordinateType>(v.z));
	}

	//! R9h: reverse of toCCVector3() -- needed to read an existing edge's own (possibly
	//! extended) geometry back into engine-side doubles for resolveEdgeRelation().
	CCVector3d toCCVector3d(const CCVector3& v)
	{
		return CCVector3d(v.x, v.y, v.z);
	}

	//! R9c/V2 finding: a bare ccHObject group is invisible+visibility-locked by default
	//! (ccHObject's base constructor) -- make our own results groups visible/unlockable
	//! from the start, same reasoning as the corner-point fix in createCornerEntity().
	ccHObject* makeResultsGroup(const QString& name)
	{
		ccHObject* group = new ccHObject(name);
		group->setVisible(true);
		group->lockVisibility(false);
		return group;
	}
}

qPlaneRelations::qPlaneRelations(QObject* parent)
	: QObject(parent)
	, ccStdPluginInterface(":/CC/plugin/qPlaneRelations/info.json")
	, m_interactiveModeActive(false)
	, m_interactiveWindow(nullptr)
	, m_previousInteractionMode(ccGLWindowInterface::MODE_TRANSFORM_CAMERA)
	, m_hasAnchor(false)
	, m_anchorEntity(nullptr)
	, m_anchorPoint3D(0, 0, 0)
	, m_rubberBandVertices(nullptr)
	, m_rubberBand(nullptr)
	, m_anchorMarkerVertices(nullptr)
	, m_anchorMarker(nullptr)
	, m_action(nullptr)
	, m_dialog(nullptr)
	, m_resultsRoot(nullptr)
	, m_computeRequestCounter(0)
{
}

void qPlaneRelations::onNewSelection(const ccHObject::Container& selectedEntities)
{
	if (!m_action)
	{
		return;
	}

	// A cheap gate only: any non-empty selection enables the action. The exact count of
	// planar entities (>= 2 after recursive collection) is only known once we actually
	// collect, which happens on doAction().
	m_action->setEnabled(!selectedEntities.empty());
}

QList<QAction*> qPlaneRelations::getActions()
{
	if (!m_action)
	{
		m_action = new QAction(tr("Plane Relations"), this);
		m_action->setToolTip(getDescription());
		m_action->setIcon(getIcon());
		connect(m_action, &QAction::triggered, this, &qPlaneRelations::doAction);
	}

	return { m_action };
}

void qPlaneRelations::doAction()
{
	if (!m_app)
	{
		return;
	}

	if (m_app->getSelectedEntities().empty())
	{
		ccLog::Error("[qPlaneRelations] Select at least one entity containing planar entities.");
		return;
	}

	if (!m_dialog)
	{
		m_dialog = new PlaneRelationsDialog(m_app->getMainWindow());
		connect(m_dialog, &PlaneRelationsDialog::computeRequested, this, &qPlaneRelations::onComputeRequested);
		connect(m_dialog, &PlaneRelationsDialog::pickPairButtonClicked, this, &qPlaneRelations::onPickPairButtonClicked);
		connect(m_dialog, &PlaneRelationsDialog::aboutToCloseWhileActive, this, &qPlaneRelations::onDialogClosingWhileActive);
		connect(m_dialog, &PlaneRelationsDialog::hidePointCloudsToggled, this, &qPlaneRelations::onHidePointCloudsToggled);
		connect(m_dialog, &PlaneRelationsDialog::hidePlanesToggled, this, &qPlaneRelations::onHidePlanesToggled);
		connect(m_dialog, &PlaneRelationsDialog::updateCornersRequested, this, &qPlaneRelations::onUpdateCornersRequested);
	}

	// R9c: opening the dialog is passive -- no computation, no deletion of existing
	// results, no new entities. Only the "Compute Relations" button (onComputeRequested)
	// triggers a run; see AGENTS.md/projectPlan.md R9c for the acceptance rationale.
	//
	// R9f/B5 mitigation: only force-activate when the dialog isn't already the active
	// window. Calling raise()/activateWindow() unconditionally on every doAction() (even
	// when the dialog was already open and focused) issues a redundant OS-level activation
	// request; see PlaneRelationsDialog::showEvent() for the other half of this fix.
	const bool wasVisible = m_dialog->isVisible();
	m_dialog->show();
	if (!wasVisible || !m_dialog->isActiveWindow())
	{
		m_dialog->raise();
		m_dialog->activateWindow();
	}
}

void qPlaneRelations::onComputeRequested()
{
	// R9k/B5 diagnosis (see the m_computeRequestCounter doc comment in the header): logged
	// unconditionally, before the m_dialog null-check, so a "missing" log entry for a physical
	// click unambiguously means the click never reached this slot at all.
	++m_computeRequestCounter;
	ccLog::Print(QString("[PlaneRelations] onComputeRequested() entry #%1").arg(m_computeRequestCounter));

	if (!m_dialog)
	{
		return;
	}
	computeAndBuildResults(m_dialog->relationParams());
}

void qPlaneRelations::onUpdateCornersRequested()
{
	if (!m_app || !m_dialog)
	{
		return;
	}

	// R9h/B7: same scoping as Compute Relations (current selection's common ancestor) --
	// the natural workflow is to still have the relevant planes selected (they were needed
	// to open the dialog and/or Pick-Pair against in the first place).
	const std::vector<PlanarEntityAdapter::CollectedEntity> collected =
	    PlanarEntityAdapter::collect(m_app->getSelectedEntities());
	if (collected.size() < 2)
	{
		m_dialog->setStatusMessage(tr("Update Corners: select at least 2 planar entities first."));
		return;
	}

	std::vector<ccHObject*> sourceEntities;
	sourceEntities.reserve(collected.size());
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		sourceEntities.push_back(item.entity);
	}
	ccHObject* commonParent = findCommonAncestor(sourceEntities);
	ccHObject* root = findExistingResultsRoot(commonParent);
	if (!root)
	{
		m_dialog->setStatusMessage(tr("Update Corners: no existing edges found for this selection."));
		return;
	}

	QStringList skipped;
	const int cornerCount = rebuildCornersFromExistingEdges(root, collected, m_dialog->relationParams(), &skipped);

	QString message = tr("Update Corners: %1 corner(s) from existing edges.").arg(cornerCount);
	if (!skipped.isEmpty())
	{
		message += tr(" %1 edge(s) skipped (legacy/unresolvable).").arg(skipped.size());
	}
	m_dialog->setStatusMessage(message);
}

ccPolyline* qPlaneRelations::createEdgeEntity(const PlaneRelation& relation, ccHObject* entityA,
                                              ccHObject* entityB, bool interactive /*=false*/) const
{
	const QString nameA = entityA->getName();
	const QString nameB = entityB->getName();

	ccPointCloud* vertices = new ccPointCloud();
	if (!vertices->reserve(2))
	{
		delete vertices;
		return nullptr;
	}
	vertices->addPoint(toCCVector3(relation.edgeStart));
	vertices->addPoint(toCCVector3(relation.edgeEnd));

	ccPolyline* edge = new ccPolyline(vertices);
	edge->addChild(vertices);
	if (!edge->reserve(2))
	{
		delete edge; // deletes the child vertices cloud too (DP_PARENT_OF_OTHER default)
		return nullptr;
	}
	// Open 2-point line, not a closed contour (deviates from the ccFacet.cpp:265-269
	// template on purpose, see projectPlan.md Abschnitt 3 -- setClosed(false)).
	edge->addPointIndex(0, 2);
	edge->setClosed(false);
	edge->setName(QString("Edge %1 ∩ %2").arg(nameA, nameB));

	QVariantMap metadata;
	metadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	metadata[kMetaType] = interactive ? QStringLiteral("InteractiveEdge") : QStringLiteral("IntersectionEdge");
	metadata[kMetaAngleDeg] = relation.angleDeg;
	metadata[kMetaOrthogonal] = relation.orthogonal;
	metadata[kMetaLength] = relation.edgeLength;
	metadata[kMetaSourceA] = nameA;
	metadata[kMetaSourceB] = nameB;
	metadata[kMetaSourceAUniqueId] = entityA->getUniqueID();
	metadata[kMetaSourceBUniqueId] = entityB->getUniqueID();
	metadata[kMetaDirX] = relation.edgeDirection.x;
	metadata[kMetaDirY] = relation.edgeDirection.y;
	metadata[kMetaDirZ] = relation.edgeDirection.z;
	metadata[kMetaExtended] = (relation.extendedStart || relation.extendedEnd);
	metadata[kMetaClippedLength] = relation.clippedLength;
	metadata[kMetaSource] = interactive ? QString(kSourceInteractive) : QString(kSourceAuto);
	if (interactive)
	{
		metadata[kMetaForced] = relation.forced;
	}
	edge->setMetaData(metadata, true);

	return edge;
}

ccPointCloud* qPlaneRelations::createCornerEntity(const CornerPoint& corner, const QString& nameA,
                                                  const QString& nameB, const QString& nameC) const
{
	ccPointCloud* cloud = new ccPointCloud();
	if (!cloud->reserve(1))
	{
		delete cloud;
		return nullptr;
	}
	cloud->addPoint(toCCVector3(corner.position));
	cloud->setName(QString("Corner %1 ∩ %2 ∩ %3").arg(nameA, nameB, nameC));
	cloud->setPointSize(kCornerPointSize);
	cloud->setColor(kCornerColor);
	cloud->showColors(true);
	// R9c/V2 finding: a bare ccPointCloud is NOT visible by default (ccHObject's base
	// constructor sets visible=false, lockVisibility=true; unlike ccPolyline, which
	// overrides this itself) -- without this, corner markers are silently invisible and
	// can't even be un-hidden via the Properties panel (locked).
	cloud->setVisible(true);
	cloud->lockVisibility(false);

	QVariantMap metadata;
	metadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	metadata[kMetaType] = QStringLiteral("CornerPoint");
	metadata[kMetaSourceA] = nameA;
	metadata[kMetaSourceB] = nameB;
	metadata[kMetaSourceC] = nameC;
	metadata[kMetaEdgeCount] = corner.edgeCount;
	// R9d: corner points only ever come from a "Compute Relations" run.
	metadata[kMetaSource] = QString(kSourceAuto);
	cloud->setMetaData(metadata, true);

	return cloud;
}

ccHObject* qPlaneRelations::findCommonAncestor(const std::vector<ccHObject*>& entities) const
{
	ccHObject* fallback = m_app ? m_app->dbRootObject() : nullptr;
	if (entities.empty())
	{
		return fallback;
	}

	auto ancestorChainRootFirst = [](ccHObject* entity) {
		std::vector<ccHObject*> chain;
		for (ccHObject* node = entity; node != nullptr; node = node->getParent())
		{
			chain.push_back(node);
		}
		std::reverse(chain.begin(), chain.end());
		return chain;
	};

	std::vector<ccHObject*> lcaChain = ancestorChainRootFirst(entities.front());
	for (size_t i = 1; i < entities.size() && !lcaChain.empty(); ++i)
	{
		const std::vector<ccHObject*> chain = ancestorChainRootFirst(entities[i]);
		size_t commonLen = 0;
		while (commonLen < lcaChain.size() && commonLen < chain.size() && lcaChain[commonLen] == chain[commonLen])
		{
			++commonLen;
		}
		lcaChain.resize(commonLen);
	}

	return lcaChain.empty() ? fallback : lcaChain.back();
}

ccHObject* qPlaneRelations::findExistingResultsRoot(ccHObject* parent) const
{
	if (!parent)
	{
		return nullptr;
	}

	for (unsigned i = 0; i < parent->getChildrenNumber(); ++i)
	{
		ccHObject* child = parent->getChild(i);
		if (child && child->getMetaData(kMetaCollectionType).toString() == QStringLiteral("RelationResults"))
		{
			return child;
		}
	}

	return nullptr;
}

void qPlaneRelations::attachResultsRoot(ccHObject* root, ccHObject* parent)
{
	if (!m_app || !root)
	{
		return;
	}

	// If the common ancestor is the DB root itself, addToDB()'s existing null-parent path
	// already does the right thing -- only reparent explicitly for a "real" common ancestor
	// deeper in the tree (see ccDBRoot::addElement() finding, projectPlan.md Abschnitt 3).
	if (parent && parent != m_app->dbRootObject())
	{
		parent->addChild(root);
	}
	m_app->addToDB(root);
}

ccHObject* qPlaneRelations::findInteractiveGroup(ccHObject* root) const
{
	if (!root)
	{
		return nullptr;
	}

	for (unsigned i = 0; i < root->getChildrenNumber(); ++i)
	{
		ccHObject* child = root->getChild(i);
		if (child && child->getMetaData(kMetaCollectionType).toString() == QString(kCollectionTypeInteractiveGroup))
		{
			return child;
		}
	}

	return nullptr;
}

ccHObject* qPlaneRelations::findOrCreateInteractiveGroup(ccHObject* root)
{
	if (ccHObject* existing = findInteractiveGroup(root))
	{
		return existing;
	}
	if (!root)
	{
		return nullptr;
	}

	ccHObject* group = makeResultsGroup(kInteractiveGroupName);
	QVariantMap metadata;
	metadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	metadata[kMetaCollectionType] = QString(kCollectionTypeInteractiveGroup);
	group->setMetaData(metadata, true);
	// Same "already-parented, then addToDB()" pattern as attachResultsRoot() itself uses --
	// `root` is never the DB root here, so this always takes the reparenting branch.
	attachResultsRoot(group, root);
	return group;
}

void qPlaneRelations::refreshResultsView() const
{
	// V12: m_app->redrawAll(false) is the pattern this class already uses for a post-mutation
	// refresh (hideObstructingClouds()/restoreObstructingClouds()/hidePlanarCandidates()/
	// restorePlanarCandidates()) -- only2D=false because new/removed 3D geometry (edges,
	// corner-point clouds) needs a real 3D repaint, not just an overlay/2D update.
	if (m_app)
	{
		m_app->redrawAll(false);
	}
}

bool qPlaneRelations::resolveEdgeRelation(ccPolyline* edge,
                                         const std::vector<PlanarEntityAdapter::CollectedEntity>& collected,
                                         PlaneRelation& outRelation) const
{
	if (!edge || edge->size() < 2)
	{
		return false;
	}
	if (!edge->hasMetaData(kMetaSourceAUniqueId) || !edge->hasMetaData(kMetaSourceBUniqueId))
	{
		// Legacy edge, created before R9h -- no unique-ID metadata to resolve against.
		return false;
	}

	const unsigned uidA = edge->getMetaData(kMetaSourceAUniqueId).toUInt();
	const unsigned uidB = edge->getMetaData(kMetaSourceBUniqueId).toUInt();

	int indexA = -1;
	int indexB = -1;
	for (size_t i = 0; i < collected.size(); ++i)
	{
		if (collected[i].entity->getUniqueID() == uidA)
		{
			indexA = static_cast<int>(i);
		}
		if (collected[i].entity->getUniqueID() == uidB)
		{
			indexB = static_cast<int>(i);
		}
	}
	if (indexA < 0 || indexB < 0 || indexA == indexB)
	{
		// One (or both) source planes aren't part of the current collection.
		return false;
	}

	const CCVector3* p0 = edge->getPoint(0);
	const CCVector3* p1 = edge->getPoint(1);
	if (!p0 || !p1)
	{
		return false;
	}

	PlaneRelation relation;
	relation.indexA = std::min(indexA, indexB);
	relation.indexB = std::max(indexA, indexB);
	relation.type = RelationType::Intersecting;
	relation.hasEdge = true;
	relation.edgeStart = toCCVector3d(*p0);
	relation.edgeEnd = toCCVector3d(*p1);
	CCVector3d dir = relation.edgeEnd - relation.edgeStart;
	relation.edgeLength = dir.norm();
	if (relation.edgeLength > 1e-12)
	{
		dir /= relation.edgeLength;
	}
	relation.edgeDirection = dir;

	outRelation = relation;
	return true;
}

void qPlaneRelations::collectResolvedEdgeRelations(ccHObject* group,
                                                   const std::vector<PlanarEntityAdapter::CollectedEntity>& collected,
                                                   std::vector<PlaneRelation>& outRelations,
                                                   QStringList* skippedEdgeNames) const
{
	if (!group)
	{
		return;
	}

	for (unsigned i = 0; i < group->getChildrenNumber(); ++i)
	{
		ccHObject* child = group->getChild(i);
		if (!child || !child->isKindOf(CC_TYPES::POLY_LINE))
		{
			continue;
		}
		ccPolyline* edge = static_cast<ccPolyline*>(child);

		PlaneRelation relation;
		if (resolveEdgeRelation(edge, collected, relation))
		{
			outRelations.push_back(relation);
		}
		else if (skippedEdgeNames)
		{
			skippedEdgeNames->push_back(edge->getName());
		}
	}
}

int qPlaneRelations::rebuildCornersFromExistingEdges(ccHObject* root,
                                                     const std::vector<PlanarEntityAdapter::CollectedEntity>& collected,
                                                     const RelationParams& params,
                                                     QStringList* skippedEdgeNames) const
{
	if (!root || !m_app)
	{
		return 0;
	}

	std::vector<PlanarSurface> surfaces;
	surfaces.reserve(collected.size());
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		surfaces.push_back(item.surface);
	}

	// B7: ALL edges under this root are corner input, regardless of Source -- root's own
	// direct children (auto edges; the Interactive subfolder itself is a plain group, not a
	// ccPolyline, so collectResolvedEdgeRelations() skips it here) plus the Interactive
	// subfolder's own children.
	std::vector<PlaneRelation> relations;
	collectResolvedEdgeRelations(root, collected, relations, skippedEdgeNames);
	collectResolvedEdgeRelations(findInteractiveGroup(root), collected, relations, skippedEdgeNames);

	const std::vector<CornerPoint> corners = RelationEngine::computeCornerPoints(surfaces, relations, params);

	// Replace only the "auto" corner-point entities -- edges are never touched here.
	std::vector<ccHObject*> oldCorners;
	for (unsigned i = 0; i < root->getChildrenNumber(); ++i)
	{
		ccHObject* child = root->getChild(i);
		if (child && child->getMetaData(kMetaType).toString() == QStringLiteral("CornerPoint")
		    && child->getMetaData(kMetaSource).toString() == QString(kSourceAuto))
		{
			oldCorners.push_back(child);
		}
	}
	for (ccHObject* child : oldCorners)
	{
		m_app->removeFromDB(child, true);
	}

	int cornerCount = 0;
	for (const CornerPoint& corner : corners)
	{
		const QString nameA = collected[corner.indexA].entity->getName();
		const QString nameB = collected[corner.indexB].entity->getName();
		const QString nameC = collected[corner.indexC].entity->getName();

		ccPointCloud* cornerEntity = createCornerEntity(corner, nameA, nameB, nameC);
		if (cornerEntity)
		{
			root->addChild(cornerEntity);
			++cornerCount;
		}
	}

	QVariantMap rootMetadata;
	rootMetadata[kMetaCornerCount] = cornerCount;
	root->setMetaData(rootMetadata, true);

	// R9k/B9: rebuildCornersFromExistingEdges() only ever reuses an existing root (it returns
	// early above if findExistingResultsRoot() found none) -- it never goes through
	// attachResultsRoot()'s addToDB(), so without this the new/replaced corner-point entities
	// sat in the DB tree unseen until an unrelated viewport change forced a repaint (V11).
	refreshResultsView();

	return cornerCount;
}

void qPlaneRelations::computeAndBuildResults(const RelationParams& params)
{
	if (!m_app)
	{
		return;
	}

	const std::vector<PlanarEntityAdapter::CollectedEntity> collected =
	    PlanarEntityAdapter::collect(m_app->getSelectedEntities());

	ccLog::Print(QString("[qPlaneRelations] Collected %1 planar entities:").arg(collected.size()));
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		ccLog::Print(QString("[qPlaneRelations]   '%1' (%2, %3 boundary points)")
		                 .arg(item.entity->getName(),
		                      item.entity->isKindOf(CC_TYPES::PLANE) ? "plane" : "facet")
		                 .arg(item.surface.boundary.size()));
	}

	if (collected.size() < 2)
	{
		ccLog::Warning("[qPlaneRelations] Need at least 2 planar entities (ccPlane/ccFacet) in the selection.");
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("%1 entities collected -- need at least 2.").arg(collected.size()));
		}
		return;
	}

	// R8: results are scoped to the common ancestor of THIS run's source entities -- only a
	// previous results root under that same ancestor is replaced (found via metadata, not via
	// m_resultsRoot), so a run on a different cloud/scene doesn't wipe out unrelated results.
	std::vector<ccHObject*> sourceEntities;
	sourceEntities.reserve(collected.size());
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		sourceEntities.push_back(item.entity);
	}
	ccHObject* commonParent = findCommonAncestor(sourceEntities);
	// R9d: replace only THIS run's own previous "auto" results -- an existing root (if any)
	// is reused in place, and only its direct children tagged PlaneRelations.Source=="auto"
	// are removed. Interactive edges (under the "Interactive" subfolder) and anything
	// without our tag (foreign/legacy content) survive untouched.
	ccHObject* root = findExistingResultsRoot(commonParent);
	bool isNewRoot = false;
	if (root)
	{
		std::vector<ccHObject*> autoChildren;
		for (unsigned i = 0; i < root->getChildrenNumber(); ++i)
		{
			ccHObject* child = root->getChild(i);
			if (child && child->getMetaData(kMetaSource).toString() == QString(kSourceAuto))
			{
				autoChildren.push_back(child);
			}
		}
		for (ccHObject* child : autoChildren)
		{
			m_app->removeFromDB(child, true);
		}
	}
	else
	{
		root = makeResultsGroup("Plane Relations");
		isNewRoot = true;
	}

	std::vector<PlanarSurface> surfaces;
	surfaces.reserve(collected.size());
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		surfaces.push_back(item.surface);
	}

	// R9h/B7: an auto pass must not create a duplicate edge for a pair already represented by
	// an interactive edge, and the corner step must still see that interactive edge. Resolve
	// the (untouched) Interactive subfolder's edges against THIS run's collection first.
	std::vector<PlaneRelation> manualRelations;
	QStringList skippedInteractiveEdges;
	collectResolvedEdgeRelations(findInteractiveGroup(root), collected, manualRelations, &skippedInteractiveEdges);
	std::vector<std::pair<int, int>> excludePairs;
	excludePairs.reserve(manualRelations.size());
	for (const PlaneRelation& manual : manualRelations)
	{
		excludePairs.emplace_back(manual.indexA, manual.indexB);
	}

	std::vector<PlaneRelation> relations = RelationEngine::computeRelations(surfaces, params, excludePairs);
	const size_t autoRelationCount = relations.size();

	// R5/R6/R9h: corner points are computed from (and can extend) the pairwise edges above,
	// PLUS the interactive edges resolved as manual input -- must run before the auto edges are
	// turned into ccPolylines, so the extended geometry is what actually gets built. The manual
	// relations are only ever read here (never turned into entities of their own -- the
	// interactive edges already exist in the tree, untouched).
	std::vector<PlaneRelation> combined = relations;
	combined.insert(combined.end(), manualRelations.begin(), manualRelations.end());
	const std::vector<CornerPoint> corners = RelationEngine::computeCornerPoints(surfaces, combined, params);
	relations.assign(combined.begin(), combined.begin() + static_cast<long>(autoRelationCount));

	int edgeCount = 0;
	std::vector<RelationTableRow> tableRows;
	tableRows.reserve(relations.size());
	for (const PlaneRelation& relation : relations)
	{
		ccHObject* entityA = collected[relation.indexA].entity;
		ccHObject* entityB = collected[relation.indexB].entity;

		RelationTableRow row;
		row.nameA = entityA->getName();
		row.nameB = entityB->getName();
		row.type = relation.type;
		row.angleDeg = relation.angleDeg;
		row.hasDistance = (relation.type != RelationType::Intersecting);
		row.distance = relation.distance;
		row.hasEdge = relation.hasEdge;
		row.edgeLength = relation.edgeLength;
		row.orthogonal = relation.orthogonal;
		tableRows.push_back(row);

		if (!relation.hasEdge)
		{
			continue;
		}

		ccPolyline* edge = createEdgeEntity(relation, entityA, entityB);
		if (edge)
		{
			root->addChild(edge);
			++edgeCount;
		}
	}

	int cornerCount = 0;
	for (const CornerPoint& corner : corners)
	{
		const QString nameA = collected[corner.indexA].entity->getName();
		const QString nameB = collected[corner.indexB].entity->getName();
		const QString nameC = collected[corner.indexC].entity->getName();

		ccPointCloud* cornerEntity = createCornerEntity(corner, nameA, nameB, nameC);
		if (cornerEntity)
		{
			root->addChild(cornerEntity);
			++cornerCount;
		}
	}

	if (m_dialog)
	{
		m_dialog->setRelationRows(tableRows);
	}

	QVariantMap rootMetadata;
	rootMetadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	rootMetadata[kMetaCollectionType] = QStringLiteral("RelationResults");
	rootMetadata[kMetaSourcePlugin] = QStringLiteral("qPlaneRelations");
	rootMetadata[kMetaEntityCount] = static_cast<int>(collected.size());
	rootMetadata[kMetaPairCount] = static_cast<int>(relations.size());
	rootMetadata[kMetaCornerCount] = cornerCount;
	root->setMetaData(rootMetadata, true);

	if (isNewRoot)
	{
		attachResultsRoot(root, commonParent);
	}
	m_resultsRoot = root;

	// R9k/B9: unconditional -- the isNewRoot branch above already redraws via
	// attachResultsRoot()'s addToDB(autoRedraw=true default), but every subsequent run on the
	// same scope reuses `root` and only ever called addChild()/removeFromDB() on its children
	// (no redraw of its own, V11 finding), which is exactly the reported "Update Corners/second
	// Compute Relations doesn't show results until you zoom" symptom (B9, and B5's revised
	// hypothesis). Calling it here regardless of isNewRoot keeps this a single, central
	// post-mutation refresh instead of duplicating the call at every entity-creation site.
	refreshResultsView();

	// Status line wording per projectPlan.md Abschnitt 5/R4+R6: "N Entitaeten, M Paare,
	// K Kanten, C Ecken".
	ccLog::Print(QString("[qPlaneRelations] %1 Entitaeten, %2 Paare, %3 Kanten, %4 Ecken.")
	                 .arg(collected.size())
	                 .arg(relations.size())
	                 .arg(edgeCount)
	                 .arg(cornerCount));
	// R9k/B5 diagnosis: pairs with the onComputeRequested() entry log -- together they show
	// whether a given physical click both reached the slot AND ran to completion.
	ccLog::Print(QString("[PlaneRelations] computeAndBuildResults() done: %1 relations, %2 edges, %3 corners, root %4.")
	                 .arg(relations.size())
	                 .arg(edgeCount)
	                 .arg(cornerCount)
	                 .arg(isNewRoot ? QStringLiteral("new") : QStringLiteral("reused")));
	if (m_dialog)
	{
		QString message = tr("%1 Entitaeten, %2 Paare, %3 Kanten, %4 Ecken.")
		                       .arg(collected.size())
		                       .arg(relations.size())
		                       .arg(edgeCount)
		                       .arg(cornerCount);
		if (!skippedInteractiveEdges.isEmpty())
		{
			message += tr(" (%1 interactive edge(s) skipped for corner detection: legacy/unresolvable.)")
			               .arg(skippedInteractiveEdges.size());
		}
		m_dialog->setStatusMessage(message);
	}
}

// --- R9: interactive click-move-click mode ------------------------------------------------
//
// Deliberately does NOT go through ccPickingHub (that would toggle the window's persistent
// m_pickingMode, colliding with any other picking listener); instead it calls
// ccGLWindowInterface::startPicking(POINT_OR_TRIANGLE_PICKING) on demand, at confirmed click
// positions only (see projectPlan.md Abschnitt 3, F6-F10 facts). The camera interaction mode
// itself is left untouched -- only the signal flags needed to observe clicks/moves/releases
// are added on top (T4b/T16 pattern, AGENTS.md).

void qPlaneRelations::startInteractiveMode()
{
	if (m_interactiveModeActive || !m_app)
	{
		return;
	}

	ccGLWindowInterface* window = m_app->getActiveGLWindow();
	if (!window)
	{
		ccLog::Warning("[qPlaneRelations] No active 3D view -- cannot start Pick Pair mode.");
		return;
	}

	if (!m_app->pickingHub())
	{
		ccLog::Warning("[qPlaneRelations] No picking hub available -- cannot start Pick Pair mode.");
		return;
	}

	m_interactiveWindow = window;
	m_previousInteractionMode = window->getInteractionMode();

	connect(window->signalEmitter(), &ccGLWindowSignalEmitter::mouseMoved, this, &qPlaneRelations::onInteractiveMouseMoved, Qt::UniqueConnection);
	connect(window->signalEmitter(), &ccGLWindowSignalEmitter::aboutToClose, this, &qPlaneRelations::onInteractiveWindowAboutToClose, Qt::UniqueConnection);

	// Rotation/pan/zoom stay exactly as they were -- only additively enable the mouse-move
	// signal this mode needs for the rubber-band overlay (never INTERACT_SEND_ALL_SIGNALS,
	// see AGENTS.md). Picking itself goes through ccPickingHub below, which manages the
	// window's picking mode on its own.
	window->setInteractionMode(m_previousInteractionMode | ccGLWindowInterface::INTERACT_SIG_MOUSE_MOVED);

	// exclusive=true: this mode owns picking for as long as it's active (matches
	// ccTracePolylineTool/ccPointPairRegistrationDlg precedent). POINT_OR_TRIANGLE_PICKING,
	// never ENTITY_PICKING (see F6 fact) -- ccPlane/ccFacet are triangle-pickable.
	if (!m_app->pickingHub()->addListener(this, true, true, ccGLWindowInterface::POINT_OR_TRIANGLE_PICKING))
	{
		ccLog::Warning("[qPlaneRelations] Another tool is already using point/triangle picking -- stop it first.");
		window->setInteractionMode(m_previousInteractionMode);
		window->signalEmitter()->disconnect(this);
		m_interactiveWindow = nullptr;
		return;
	}

	if (m_escapeFilterWidget)
	{
		m_escapeFilterWidget->removeEventFilter(this);
	}
	m_escapeFilterWidget = window->asWidget();
	m_escapeFilterWidget->installEventFilter(this);

	m_hasAnchor = false;
	m_anchorEntity = nullptr;
	m_interactiveModeActive = true;

	if (m_dialog)
	{
		m_dialog->setPickPairActive(true);
		m_dialog->setStatusMessage(tr("Pick Pair: click a plane to set the anchor."));
	}
}

void qPlaneRelations::stopInteractiveMode()
{
	if (!m_interactiveModeActive)
	{
		return;
	}

	cancelCurrentGesture();

	if (m_app && m_app->pickingHub())
	{
		m_app->pickingHub()->removeListener(this);
	}
	if (m_interactiveWindow)
	{
		m_interactiveWindow->signalEmitter()->disconnect(this);
		m_interactiveWindow->setInteractionMode(m_previousInteractionMode);
	}
	if (m_escapeFilterWidget)
	{
		m_escapeFilterWidget->removeEventFilter(this);
	}
	m_escapeFilterWidget = nullptr;
	m_interactiveWindow = nullptr;
	m_interactiveModeActive = false;

	// R9e: "Hide point clouds" is scoped to the interactive mode -- restore whatever it
	// hid on any mode exit (Keep/ESC-stage-2/dialog close), not just an explicit uncheck.
	restoreObstructingClouds();

	if (m_dialog)
	{
		m_dialog->setPickPairActive(false);
		m_dialog->setHidePointCloudsChecked(false);
		m_dialog->setStatusMessage(tr("Pick Pair mode ended."));
	}
}

std::vector<ccHObject*> qPlaneRelations::collectObstructingClouds() const
{
	std::vector<ccHObject*> clouds;
	if (!m_app)
	{
		return clouds;
	}
	ccHObject* dbRoot = m_app->dbRootObject();
	if (!dbRoot)
	{
		return clouds;
	}

	// R9j: every ccPointCloud in the ENTIRE DB tree can obstruct a pick, not just the
	// ancestor clouds of the currently selected candidates (R9e's original heuristic missed
	// sibling clouds -- e.g. a raw scan cloud sitting next to, not above, its SeededPlane
	// result planes -- confirmed practice-relevant, see session-handoff.md). Excluded: this
	// plugin's own results -- a whole "RelationResults" subtree is skipped without recursing
	// into it at all, which covers corner-point markers (themselves ccPointClouds!) and every
	// edge's own 2-point vertex cloud in one check, without needing per-node metadata lookups.
	std::vector<ccHObject*> toVisit;
	toVisit.push_back(dbRoot);
	while (!toVisit.empty())
	{
		ccHObject* node = toVisit.back();
		toVisit.pop_back();

		if (node->getMetaData(kMetaCollectionType).toString() == QStringLiteral("RelationResults"))
		{
			continue; // skip this results root AND everything under it
		}
		if (node != dbRoot && node->isKindOf(CC_TYPES::POINT_CLOUD))
		{
			clouds.push_back(node);
		}
		for (unsigned i = 0; i < node->getChildrenNumber(); ++i)
		{
			toVisit.push_back(node->getChild(i));
		}
	}

	return clouds;
}

void qPlaneRelations::hideObstructingClouds()
{
	if (!m_hiddenCloudsPreviousVisibility.empty())
	{
		// Already hidden -- don't clobber the remembered pre-hide state.
		return;
	}

	for (ccHObject* cloud : collectObstructingClouds())
	{
		m_hiddenCloudsPreviousVisibility.emplace_back(cloud, cloud->isVisible());
		cloud->setVisible(false);
	}

	if (m_app && !m_hiddenCloudsPreviousVisibility.empty())
	{
		m_app->redrawAll(false);
	}
}

void qPlaneRelations::restoreObstructingClouds()
{
	if (m_hiddenCloudsPreviousVisibility.empty())
	{
		return;
	}

	for (const std::pair<ccHObject*, bool>& entry : m_hiddenCloudsPreviousVisibility)
	{
		if (entry.first)
		{
			entry.first->setVisible(entry.second);
		}
	}
	m_hiddenCloudsPreviousVisibility.clear();

	if (m_app)
	{
		m_app->redrawAll(false);
	}
}

void qPlaneRelations::onHidePointCloudsToggled(bool checked)
{
	if (checked)
	{
		hideObstructingClouds();
	}
	else
	{
		restoreObstructingClouds();
	}
}

std::vector<ccHObject*> qPlaneRelations::collectPlanarCandidates() const
{
	std::vector<ccHObject*> entities;
	if (!m_app)
	{
		return entities;
	}

	const std::vector<PlanarEntityAdapter::CollectedEntity> collected =
	    PlanarEntityAdapter::collect(m_app->getSelectedEntities());
	entities.reserve(collected.size());
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		entities.push_back(item.entity);
	}
	return entities;
}

void qPlaneRelations::hidePlanarCandidates()
{
	if (!m_hiddenPlanesPreviousVisibility.empty())
	{
		// Already hidden -- don't clobber the remembered pre-hide state.
		return;
	}

	for (ccHObject* entity : collectPlanarCandidates())
	{
		m_hiddenPlanesPreviousVisibility.emplace_back(entity, entity->isVisible());
		entity->setVisible(false);
	}

	if (m_app && !m_hiddenPlanesPreviousVisibility.empty())
	{
		m_app->redrawAll(false);
	}
}

void qPlaneRelations::restorePlanarCandidates()
{
	if (m_hiddenPlanesPreviousVisibility.empty())
	{
		return;
	}

	for (const std::pair<ccHObject*, bool>& entry : m_hiddenPlanesPreviousVisibility)
	{
		if (entry.first)
		{
			entry.first->setVisible(entry.second);
		}
	}
	m_hiddenPlanesPreviousVisibility.clear();

	if (m_app)
	{
		m_app->redrawAll(false);
	}
}

void qPlaneRelations::onHidePlanesToggled(bool checked)
{
	// R9g/B6: deliberately independent of the interactive mode's lifecycle -- unlike "Hide
	// point clouds", NOT restored by stopInteractiveMode()/ESC (see PlaneRelationsDialog::
	// hidePlanesToggled doc comment and session-handoff.md R9g Befunde). A hidden planar
	// candidate keeps any prior setTempColor()/enableTempColor() anchor highlight untouched
	// -- setVisible() and the temp-color flags are independent in ccDrawableObject, so the
	// highlight reappears automatically once visibility is restored (verified by reading
	// ccHObject::draw()/ccDrawableObject.h, not just assumed -- see V-finding in the handoff).
	if (checked)
	{
		hidePlanarCandidates();
	}
	else
	{
		restorePlanarCandidates();
	}
}

void qPlaneRelations::cancelCurrentGesture()
{
	if (m_anchorEntity)
	{
		m_anchorEntity->enableTempColor(false);
	}
	m_anchorEntity = nullptr;
	m_hasAnchor = false;
	showOverlay(false);
	if (m_interactiveWindow)
	{
		m_interactiveWindow->redraw(true, false);
	}
}

void qPlaneRelations::setAnchor(ccHObject* entity, const CCVector3& point3D)
{
	m_anchorEntity = entity;
	m_anchorPoint3D = point3D;
	m_hasAnchor = true;
	entity->setTempColor(ccColor::Rgb(255, 200, 0)); // Farbe A
	entity->enableTempColor(true);
}

void qPlaneRelations::showOverlay(bool visible)
{
	if (visible)
	{
		if (!m_interactiveWindow || m_rubberBand)
		{
			return;
		}

		m_rubberBandVertices = new ccPointCloud();
		m_rubberBandVertices->reserve(2);
		m_rubberBandVertices->addPoint(CCVector3(0, 0, 0));
		m_rubberBandVertices->addPoint(CCVector3(0, 0, 0));
		m_rubberBandVertices->setEnabled(false);

		m_rubberBand = new ccPolyline(m_rubberBandVertices);
		m_rubberBand->addChild(m_rubberBandVertices);
		m_rubberBand->reserve(2);
		m_rubberBand->addPointIndex(0, 2);
		m_rubberBand->setClosed(false);
		m_rubberBand->set2DMode(true);
		m_rubberBand->setForeground(true);
		m_rubberBand->setWidth(2);
		m_rubberBand->setTempColor(ccColor::Rgb(255, 200, 0));
		m_interactiveWindow->addToOwnDB(m_rubberBand);

		m_anchorMarkerVertices = new ccPointCloud();
		m_anchorMarkerVertices->reserve(4);
		for (int i = 0; i < 4; ++i)
		{
			m_anchorMarkerVertices->addPoint(CCVector3(0, 0, 0));
		}
		m_anchorMarkerVertices->setEnabled(false);

		m_anchorMarker = new ccPolyline(m_anchorMarkerVertices);
		m_anchorMarker->addChild(m_anchorMarkerVertices);
		m_anchorMarker->reserve(4);
		m_anchorMarker->addPointIndex(0, 4);
		m_anchorMarker->setClosed(true);
		m_anchorMarker->set2DMode(true);
		m_anchorMarker->setForeground(true);
		m_anchorMarker->setWidth(2);
		m_anchorMarker->setTempColor(ccColor::Rgb(255, 200, 0));
		m_interactiveWindow->addToOwnDB(m_anchorMarker);
	}
	else
	{
		if (m_interactiveWindow)
		{
			if (m_rubberBand)
			{
				m_interactiveWindow->removeFromOwnDB(m_rubberBand);
				delete m_rubberBand; // also deletes the child vertices cloud (default addChild flags)
			}
			if (m_anchorMarker)
			{
				m_interactiveWindow->removeFromOwnDB(m_anchorMarker);
				delete m_anchorMarker;
			}
		}
		m_rubberBand = nullptr;
		m_rubberBandVertices = nullptr;
		m_anchorMarker = nullptr;
		m_anchorMarkerVertices = nullptr;
	}
}

void qPlaneRelations::updateOverlay(int cursorX, int cursorY)
{
	if (!m_interactiveWindow || !m_rubberBand || !m_anchorMarker || !m_hasAnchor)
	{
		return;
	}

	// Fixed end: the anchor's 3D point, reprojected every call -- stays correct even if the
	// camera was rotated/panned/zoomed between the two clicks (ccTracePolylineTool pattern,
	// projectPlan.md Abschnitt 3 F6-F10 facts).
	ccGLCameraParameters camera;
	m_interactiveWindow->getGLCameraParameters(camera);
	CCVector3d anchor2D;
	camera.project(m_anchorPoint3D, anchor2D);
	const CCVector3 anchorCentered(static_cast<PointCoordinateType>(anchor2D.x - camera.viewport[2] / 2),
	                               static_cast<PointCoordinateType>(anchor2D.y - camera.viewport[3] / 2),
	                               0);

	// Moving end: the current cursor position, in the same centered screen coordinates.
	const QPointF cursorCentered = m_interactiveWindow->toCenteredGLCoordinates(cursorX, cursorY);
	const CCVector3 cursorPoint(static_cast<PointCoordinateType>(cursorCentered.x()),
	                           static_cast<PointCoordinateType>(cursorCentered.y()),
	                           0);

	*const_cast<CCVector3*>(m_rubberBandVertices->getPointPersistentPtr(0)) = anchorCentered;
	*const_cast<CCVector3*>(m_rubberBandVertices->getPointPersistentPtr(1)) = cursorPoint;

	constexpr PointCoordinateType kHalf = 4;
	*const_cast<CCVector3*>(m_anchorMarkerVertices->getPointPersistentPtr(0)) = anchorCentered + CCVector3(-kHalf, -kHalf, 0);
	*const_cast<CCVector3*>(m_anchorMarkerVertices->getPointPersistentPtr(1)) = anchorCentered + CCVector3(kHalf, -kHalf, 0);
	*const_cast<CCVector3*>(m_anchorMarkerVertices->getPointPersistentPtr(2)) = anchorCentered + CCVector3(kHalf, kHalf, 0);
	*const_cast<CCVector3*>(m_anchorMarkerVertices->getPointPersistentPtr(3)) = anchorCentered + CCVector3(-kHalf, kHalf, 0);

	m_interactiveWindow->redraw(true, false);
}

bool qPlaneRelations::eventFilter(QObject* watched, QEvent* event)
{
	if (m_escapeFilterWidget && watched == m_escapeFilterWidget
	    && event->type() == QEvent::KeyPress
	    && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape)
	{
		if (m_hasAnchor)
		{
			// Stage 1: only abort the current gesture, the mode itself stays active.
			cancelCurrentGesture();
			if (m_dialog)
			{
				m_dialog->setStatusMessage(tr("Pick Pair: gesture cancelled -- click a plane to set the anchor."));
			}
		}
		else
		{
			// Stage 2: no gesture in progress -- exit the mode entirely.
			stopInteractiveMode();
		}
		return true;
	}

	return QObject::eventFilter(watched, event);
}

void qPlaneRelations::onPickPairButtonClicked()
{
	if (!m_interactiveModeActive)
	{
		startInteractiveMode();
	}
	else if (m_hasAnchor)
	{
		cancelCurrentGesture();
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Pick Pair: gesture cancelled -- click a plane to set the anchor."));
		}
	}
	else
	{
		stopInteractiveMode();
	}
}

void qPlaneRelations::onDialogClosingWhileActive()
{
	if (m_interactiveModeActive)
	{
		stopInteractiveMode();
	}
	// R9e: restore cloud visibility even if the checkbox was left checked with the
	// interactive mode not (or no longer) active -- closing the dialog is also a
	// "mode end" per the R9e acceptance criteria.
	restoreObstructingClouds();
	// R9g: "Hide planes" is independent of the interactive mode (see onHidePlanesToggled()),
	// but closing the dialog entirely is still one of its two documented restore triggers.
	restorePlanarCandidates();
	if (m_dialog)
	{
		m_dialog->setHidePointCloudsChecked(false);
		m_dialog->setHidePlanesChecked(false);
	}
}

void qPlaneRelations::onInteractiveMouseMoved(int x, int y, Qt::MouseButtons buttons)
{
	if (!m_interactiveModeActive)
	{
		return;
	}

	if (buttons != Qt::NoButton)
	{
		// Dragging (camera rotation/pan/zoom) -- no rubber-band update; the window's own
		// click-vs-drag discrimination independently ensures a drag never reaches
		// onItemPicked() either (see the class-level R9 doc comment in the header).
		return;
	}

	if (m_hasAnchor)
	{
		updateOverlay(x, y);
	}
}

void qPlaneRelations::onInteractiveWindowAboutToClose(ccGLWindowInterface* window)
{
	if (m_interactiveModeActive && window == m_interactiveWindow)
	{
		// The window is going away -- its own-DB overlay children go with it; just drop our
		// references instead of touching a (soon to be) dead window.
		m_interactiveWindow = nullptr;
		stopInteractiveMode();
	}
}

void qPlaneRelations::onItemPicked(const ccPickingListener::PickedItem& pickedItem)
{
	if (!m_interactiveModeActive)
	{
		return;
	}

	ccHObject* entity = pickedItem.entity;
	const CCVector3& p3D = pickedItem.P3D;
	const bool validPlanar = entity && (entity->isKindOf(CC_TYPES::PLANE) || entity->isA(CC_TYPES::FACET));
	// R9e/V4: a point-cloud hit reaches onItemPicked() like any other pick (never silently
	// dropped) -- give it a specific hint (B1 finding) instead of the generic "missed"
	// wording used for an empty-space click.
	const bool hitPointCloud = entity && entity->isKindOf(CC_TYPES::POINT_CLOUD);

	if (!m_hasAnchor)
	{
		if (!validPlanar)
		{
			if (m_dialog)
			{
				m_dialog->setStatusMessage(hitPointCloud
				    ? tr("Pick Pair: hit a point cloud -- pick a planar surface, or hide point clouds.")
				    : tr("Pick Pair: click missed a plane -- try again."));
			}
			return;
		}

		setAnchor(entity, p3D);
		showOverlay(true);
		updateOverlay(pickedItem.clickPoint.x(), pickedItem.clickPoint.y());
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Pick Pair: anchor set on '%1' -- click the second plane.").arg(entity->getName()));
		}
		return;
	}

	// An anchor is already set -- this is (an attempt at) click 2.
	if (!validPlanar)
	{
		if (m_dialog)
		{
			m_dialog->setStatusMessage(hitPointCloud
			    ? tr("Pick Pair: hit a point cloud -- anchor on '%1' kept, pick a planar surface or hide point clouds.").arg(m_anchorEntity->getName())
			    : tr("Pick Pair: click missed -- anchor on '%1' kept, pick the second plane.").arg(m_anchorEntity->getName()));
		}
		return;
	}
	if (entity == m_anchorEntity)
	{
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Pick Pair: same plane clicked again -- anchor kept, pick a different plane."));
		}
		return;
	}

	// A real, different plane: brief highlight, then resolve the gesture (edge or not) and
	// always tear it down afterwards -- the mode stays active for the next pair.
	entity->setTempColor(ccColor::Rgb(0, 200, 255)); // Farbe B
	entity->enableTempColor(true);

	const QString nameA = m_anchorEntity->getName();
	const QString nameB = entity->getName();

	PlanarSurface surfaceA;
	PlanarSurface surfaceB;
	if (!PlanarEntityAdapter::fromEntity(m_anchorEntity, surfaceA) || !PlanarEntityAdapter::fromEntity(entity, surfaceB))
	{
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Pick Pair: failed to read the geometry of '%1'/'%2'.").arg(nameA).arg(nameB));
		}
		entity->enableTempColor(false);
		cancelCurrentGesture();
		return;
	}

	const RelationParams params = m_dialog ? m_dialog->relationParams() : RelationParams();
	const ForcedEdgeResult result = RelationEngine::computeForcedEdge(surfaceA, surfaceB, params);

	if (result.reason == ForcedEdgeReason::Success)
	{
		ccHObject* commonParent = findCommonAncestor({ m_anchorEntity, entity });
		ccHObject* root = findExistingResultsRoot(commonParent);
		if (!root)
		{
			// R9 additive semantics: only a macro "Compute Relations" run replaces a results
			// root (see R8); the interactive mode creates one lazily if none exists yet.
			root = makeResultsGroup("Plane Relations");
			QVariantMap rootMetadata;
			rootMetadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
			rootMetadata[kMetaCollectionType] = QStringLiteral("RelationResults");
			rootMetadata[kMetaSourcePlugin] = QStringLiteral("qPlaneRelations");
			root->setMetaData(rootMetadata, true);
			attachResultsRoot(root, commonParent);
			m_resultsRoot = root;
		}

		// R9d: interactive edges live under an "Interactive" subfolder of the results root,
		// tagged separately from the root's own "auto" children -- Compute Relations' replace
		// sweep only removes direct children tagged Source=="auto", so this survives it.
		ccHObject* interactiveGroup = findOrCreateInteractiveGroup(root);
		ccPolyline* edge = createEdgeEntity(result.relation, m_anchorEntity, entity, true);
		if (edge && interactiveGroup)
		{
			interactiveGroup->addChild(edge);
		}

		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Pick Pair: edge '%1' created.").arg(edge ? edge->getName() : QString()));
		}
	}
	else
	{
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Pick Pair: '%1' and '%2' are parallel/coplanar -- no edge forced.").arg(nameA).arg(nameB));
		}
	}

	entity->enableTempColor(false);
	cancelCurrentGesture();
}
