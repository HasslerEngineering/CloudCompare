#include "../include/qPlaneRelations.h"
#include "../include/PlanarEntityAdapter.h"
#include "../include/PlaneRelationsDialog.h"

#include <ccColorTypes.h>
#include <ccHObject.h>
#include <ccLog.h>
#include <ccMainAppInterface.h>
#include <ccPointCloud.h>
#include <ccPolyline.h>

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
	const char* kMetaDirX = "PlaneRelations.DirX";
	const char* kMetaDirY = "PlaneRelations.DirY";
	const char* kMetaDirZ = "PlaneRelations.DirZ";
	// R6: edge extension metadata.
	const char* kMetaExtended = "PlaneRelations.Extended";
	const char* kMetaClippedLength = "PlaneRelations.ClippedLength";

	// Corner-point metadata (R6).
	const char* kMetaSourceC = "PlaneRelations.SourceC";
	const char* kMetaEdgeCount = "PlaneRelations.EdgeCount";

	// Results-Root metadata.
	const char* kMetaCollectionType = "PlaneRelations.CollectionType";
	const char* kMetaSourcePlugin = "PlaneRelations.SourcePlugin";
	const char* kMetaEntityCount = "PlaneRelations.EntityCount";
	const char* kMetaPairCount = "PlaneRelations.PairCount";
	const char* kMetaCornerCount = "PlaneRelations.CornerCount";

	//! R6: corner points must stand out clearly against edges/source geometry.
	constexpr unsigned kCornerPointSize = 8;
	const ccColor::Rgb kCornerColor = ccColor::Rgb(255, 0, 255); // magenta

	CCVector3 toCCVector3(const CCVector3d& v)
	{
		return CCVector3(static_cast<PointCoordinateType>(v.x),
		                 static_cast<PointCoordinateType>(v.y),
		                 static_cast<PointCoordinateType>(v.z));
	}
}

qPlaneRelations::qPlaneRelations(QObject* parent)
	: QObject(parent)
	, ccStdPluginInterface(":/CC/plugin/qPlaneRelations/info.json")
	, m_action(nullptr)
	, m_dialog(nullptr)
	, m_resultsRoot(nullptr)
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
	}

	// Initial run with the dialog's current (default) parameters; "Compute Relations"
	// re-runs with whatever the user has changed since.
	computeAndBuildResults(m_dialog->relationParams());

	m_dialog->show();
	m_dialog->raise();
	m_dialog->activateWindow();
}

void qPlaneRelations::onComputeRequested()
{
	if (!m_dialog)
	{
		return;
	}
	computeAndBuildResults(m_dialog->relationParams());
}

ccPolyline* qPlaneRelations::createEdgeEntity(const PlaneRelation& relation,
                                              const QString& nameA, const QString& nameB) const
{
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
	metadata[kMetaType] = QStringLiteral("IntersectionEdge");
	metadata[kMetaAngleDeg] = relation.angleDeg;
	metadata[kMetaOrthogonal] = relation.orthogonal;
	metadata[kMetaLength] = relation.edgeLength;
	metadata[kMetaSourceA] = nameA;
	metadata[kMetaSourceB] = nameB;
	metadata[kMetaDirX] = relation.edgeDirection.x;
	metadata[kMetaDirY] = relation.edgeDirection.y;
	metadata[kMetaDirZ] = relation.edgeDirection.z;
	metadata[kMetaExtended] = (relation.extendedStart || relation.extendedEnd);
	metadata[kMetaClippedLength] = relation.clippedLength;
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

	QVariantMap metadata;
	metadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	metadata[kMetaType] = QStringLiteral("CornerPoint");
	metadata[kMetaSourceA] = nameA;
	metadata[kMetaSourceB] = nameB;
	metadata[kMetaSourceC] = nameC;
	metadata[kMetaEdgeCount] = corner.edgeCount;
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
	ccHObject* oldRoot = findExistingResultsRoot(commonParent);
	if (oldRoot)
	{
		m_app->removeFromDB(oldRoot, true);
		if (oldRoot == m_resultsRoot)
		{
			m_resultsRoot = nullptr;
		}
	}

	std::vector<PlanarSurface> surfaces;
	surfaces.reserve(collected.size());
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		surfaces.push_back(item.surface);
	}

	std::vector<PlaneRelation> relations = RelationEngine::computeRelations(surfaces, params);
	// R5/R6: corner points are computed from (and can extend) the pairwise edges above --
	// must run before the edges are turned into ccPolylines, so the extended geometry is
	// what actually gets built.
	const std::vector<CornerPoint> corners = RelationEngine::computeCornerPoints(surfaces, relations, params);

	ccHObject* root = new ccHObject("Plane Relations");
	int edgeCount = 0;
	std::vector<RelationTableRow> tableRows;
	tableRows.reserve(relations.size());
	for (const PlaneRelation& relation : relations)
	{
		const QString nameA = collected[relation.indexA].entity->getName();
		const QString nameB = collected[relation.indexB].entity->getName();

		RelationTableRow row;
		row.nameA = nameA;
		row.nameB = nameB;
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

		ccPolyline* edge = createEdgeEntity(relation, nameA, nameB);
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

	attachResultsRoot(root, commonParent);
	m_resultsRoot = root;

	// Status line wording per projectPlan.md Abschnitt 5/R4+R6: "N Entitaeten, M Paare,
	// K Kanten, C Ecken".
	ccLog::Print(QString("[qPlaneRelations] %1 Entitaeten, %2 Paare, %3 Kanten, %4 Ecken.")
	                 .arg(collected.size())
	                 .arg(relations.size())
	                 .arg(edgeCount)
	                 .arg(cornerCount));
	if (m_dialog)
	{
		m_dialog->setStatusMessage(tr("%1 Entitaeten, %2 Paare, %3 Kanten, %4 Ecken.")
		                               .arg(collected.size())
		                               .arg(relations.size())
		                               .arg(edgeCount)
		                               .arg(cornerCount));
	}
}
