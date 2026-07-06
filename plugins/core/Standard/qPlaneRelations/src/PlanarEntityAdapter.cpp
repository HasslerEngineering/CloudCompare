#include "../include/PlanarEntityAdapter.h"

#include <ccFacet.h>
#include <ccPlane.h>
#include <ccPolyline.h>

#include <QStringList>
#include <QVariant>

#include <unordered_set>

namespace PlanarEntityAdapter
{
	bool fromPlane(const ccPlane* plane, PlanarSurface& surface)
	{
		if (!plane)
		{
			return false;
		}

		const CCVector3 normal = plane->getNormal();
		const CCVector3 center = plane->getCenter();

		surface.normal = CCVector3d(normal.x, normal.y, normal.z);
		surface.normal.normalize();
		surface.d = surface.normal.dot(CCVector3d(center.x, center.y, center.z));

		// Rectangle corners exactly as ccPlane::buildUp() creates them (A B C D =
		// (-x,-y) (-x,+y) (+x,+y) (+x,-y) in local coordinates), mapped through the
		// primitive's accumulated transformation.
		const PointCoordinateType halfX = plane->getXWidth() / 2;
		const PointCoordinateType halfY = plane->getYWidth() / 2;
		const ccGLMatrix& trans = plane->getTransformation();

		const CCVector3 localCorners[4] = {
			CCVector3(-halfX, -halfY, 0),
			CCVector3(-halfX, halfY, 0),
			CCVector3(halfX, halfY, 0),
			CCVector3(halfX, -halfY, 0),
		};

		surface.boundary.clear();
		surface.boundary.reserve(4);
		for (const CCVector3& local : localCorners)
		{
			const CCVector3 world = trans * local;
			surface.boundary.emplace_back(world.x, world.y, world.z);
		}

		surface.sourceName = plane->getName().toStdString();
		surface.id = static_cast<int>(plane->getUniqueID());
		return true;
	}

	bool fromFacet(const ccFacet* facet, PlanarSurface& surface)
	{
		if (!facet)
		{
			return false;
		}

		const ccPolyline* contour = facet->getContour();
		if (!contour || contour->size() < 3)
		{
			return false;
		}

		// [a,b,c,d] with ax+by+cz=d; (a,b,c) is unit (least-squares fit convention).
		const PointCoordinateType* eq = facet->getPlaneEquation();
		surface.normal = CCVector3d(eq[0], eq[1], eq[2]);
		surface.normal.normalize();
		surface.d = eq[3];

		surface.boundary.clear();
		surface.boundary.reserve(contour->size());
		for (unsigned i = 0; i < contour->size(); ++i)
		{
			const CCVector3* p = contour->getPoint(i);
			surface.boundary.emplace_back(p->x, p->y, p->z);
		}

		surface.sourceName = facet->getName().toStdString();
		surface.id = static_cast<int>(facet->getUniqueID());
		return true;
	}

	bool fromEntity(ccHObject* entity, PlanarSurface& surface)
	{
		if (!entity)
		{
			return false;
		}
		if (entity->isKindOf(CC_TYPES::PLANE))
		{
			return fromPlane(static_cast<ccPlane*>(entity), surface);
		}
		if (entity->isA(CC_TYPES::FACET))
		{
			return fromFacet(static_cast<ccFacet*>(entity), surface);
		}
		return false;
	}

	namespace
	{
		// R10b: a source entity that Pick & Trim has replaced with a trimmed ccFacet is
		// hidden and tagged Superseded rather than deleted (never lost, always inspectable) --
		// but it must not re-enter relations/corners as if it were still current geometry
		// (the trimmed facet already represents it). Same metadata key/namespace as
		// qPlaneRelations.cpp's kMetaSuperseded (duplicated literal on purpose -- this is the
		// only qCC_db-facing layer, it shouldn't depend on qPlaneRelations' private constants).
		const char* kMetaSuperseded = "PlaneRelations.Superseded";
		// R10f/B13: same key/namespace as qPlaneRelations.cpp's kMetaTrimSourceUniqueId --
		// duplicated literal on purpose, same rationale as kMetaSuperseded above.
		const char* kMetaTrimSourceUniqueId = "PlaneRelations.TrimSourceUniqueID";
		// R11d/B18: same key/namespace as qPlaneRelations.cpp's kMetaTrimSourceChain --
		// duplicated literal on purpose, same rationale as kMetaSuperseded above.
		const char* kMetaTrimSourceChain = "PlaneRelations.TrimSourceChain";

		void collectRecursive(ccHObject* entity,
		                      std::unordered_set<ccHObject*>& seen,
		                      std::vector<CollectedEntity>& result)
		{
			if (!entity || seen.count(entity) != 0)
			{
				return;
			}
			seen.insert(entity);

			if (entity->getMetaData(kMetaSuperseded).toBool())
			{
				return; // R10b: superseded by a trimmed result -- excluded, children too
			}

			if (entity->isKindOf(CC_TYPES::PLANE))
			{
				CollectedEntity collected;
				collected.entity = entity;
				if (fromPlane(static_cast<ccPlane*>(entity), collected.surface))
				{
					result.push_back(std::move(collected));
				}
			}
			else if (entity->isA(CC_TYPES::FACET))
			{
				CollectedEntity collected;
				collected.entity = entity;
				if (fromFacet(static_cast<ccFacet*>(entity), collected.surface))
				{
					result.push_back(std::move(collected));
				}
			}

			for (unsigned i = 0; i < entity->getChildrenNumber(); ++i)
			{
				collectRecursive(entity->getChild(i), seen, result);
			}
		}

		// R10f/B13: unlike collectRecursive() above, this deliberately does NOT stop at a
		// Superseded entity -- a facet that has itself since been re-trimmed (and is therefore
		// Superseded) still needs its own TrimSourceUniqueID read here, or a redirect chain of
		// more than one hop would be unreachable.
		void collectRedirectsRecursive(ccHObject* entity,
		                               std::unordered_set<ccHObject*>& seen,
		                               std::unordered_map<unsigned, unsigned>& redirects)
		{
			if (!entity || seen.count(entity) != 0)
			{
				return;
			}
			seen.insert(entity);

			if (entity->isA(CC_TYPES::FACET) && entity->hasMetaData(kMetaTrimSourceUniqueId))
			{
				const unsigned oldUid = entity->getMetaData(kMetaTrimSourceUniqueId).toUInt();
				redirects[oldUid] = entity->getUniqueID();
			}
			// R11d/B18: also redirect every ancestor UID in the full chain (not just the
			// immediate one above) -- this is what keeps resolution working once an
			// intermediate facet is DELETED rather than hidden (its own single-hop entry can
			// no longer be contributed, but the facet that replaced it still lists it here).
			if (entity->isA(CC_TYPES::FACET) && entity->hasMetaData(kMetaTrimSourceChain))
			{
				const QStringList chain = entity->getMetaData(kMetaTrimSourceChain).toStringList();
				for (const QString& uidString : chain)
				{
					bool ok = false;
					const unsigned uid = uidString.toUInt(&ok);
					if (ok)
					{
						redirects[uid] = entity->getUniqueID();
					}
				}
			}

			for (unsigned i = 0; i < entity->getChildrenNumber(); ++i)
			{
				collectRedirectsRecursive(entity->getChild(i), seen, redirects);
			}
		}
	}

	std::vector<CollectedEntity> collect(const ccHObject::Container& selection)
	{
		std::vector<CollectedEntity> result;
		std::unordered_set<ccHObject*> seen;
		for (ccHObject* entity : selection)
		{
			collectRecursive(entity, seen, result);
		}
		return result;
	}

	std::unordered_map<unsigned, unsigned> collectSupersessionRedirects(const ccHObject::Container& selection)
	{
		std::unordered_map<unsigned, unsigned> redirects;
		std::unordered_set<ccHObject*> seen;
		for (ccHObject* entity : selection)
		{
			collectRedirectsRecursive(entity, seen, redirects);
		}
		return redirects;
	}

	std::vector<TrimConstraint> readTrimConstraints(const ccHObject* entity)
	{
		std::vector<TrimConstraint> constraints;
		// R11i/B21: same key/namespace as qPlaneRelations.cpp's kMetaTrimConstraints --
		// duplicated literal on purpose, same rationale as kMetaSuperseded above. Each entry is
		// a QVariantList of 4 doubles [nx, ny, nz, d] (see createTrimmedFacetEntity()'s writer).
		if (!entity || !entity->hasMetaData("PlaneRelations.TrimConstraints"))
		{
			return constraints;
		}
		const QVariantList entries = entity->getMetaData("PlaneRelations.TrimConstraints").toList();
		constraints.reserve(static_cast<size_t>(entries.size()));
		for (const QVariant& entryVariant : entries)
		{
			const QVariantList entry = entryVariant.toList();
			if (entry.size() != 4)
			{
				continue; // malformed entry -- skip rather than crash/misinterpret
			}
			TrimConstraint c;
			c.normal = CCVector3d(entry[0].toDouble(), entry[1].toDouble(), entry[2].toDouble());
			c.d = entry[3].toDouble();
			constraints.push_back(c);
		}
		return constraints;
	}
}
