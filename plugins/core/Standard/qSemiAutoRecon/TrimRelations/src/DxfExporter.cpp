#include "../include/DxfExporter.h"

#ifdef CC_DXF_SUPPORT
#include <dl_dxf.h>
#endif

#include <QObject>

namespace DxfExporter
{
	bool IsSupported()
	{
#ifdef CC_DXF_SUPPORT
		return true;
#else
		return false;
#endif
	}

#ifdef CC_DXF_SUPPORT

	namespace
	{
		//! Same trio of category layers R13 asks for; only the ones that actually end up with
		//! entities are defined/written (an empty DXF layer table entry is harmless but adds
		//! nothing -- see V50a's "layer per category" decision).
		const char* kEdgesLayer = "EDGES";
		const char* kCornersLayer = "CORNERS";
		const char* kOutlinesLayer = "OUTLINES";

		void writeLayerDef(DL_Dxf& dxf, DL_WriterA& dw, const char* name, int colorIndex, double lineWidth)
		{
			dxf.writeLayer(dw,
			               DL_LayerData(name, 0),
			               DL_Attributes(std::string(""), colorIndex, static_cast<int>(lineWidth), "CONTINUOUS", 1.0));
		}
	}

	bool WriteDxf(const QString& filename,
	              const std::vector<DxfCsvBuilder::ExportEdge>& edges,
	              const std::vector<DxfCsvBuilder::ExportCorner>& corners,
	              const std::vector<PlanarSurface>& facets,
	              QString* errorMessage)
	{
		if (!IsSupported())
		{
			if (errorMessage)
			{
				*errorMessage = QObject::tr("DXF export not supported in this build (dxflib not compiled in).");
			}
			return false;
		}

		std::vector<const PlanarSurface*> validFacets;
		for (const PlanarSurface& f : facets)
		{
			if (f.boundary.size() >= 3)
			{
				validFacets.push_back(&f);
			}
		}

		const bool haveEdges = !edges.empty();
		const bool haveCorners = !corners.empty();
		const bool haveOutlines = !validFacets.empty();
		if (!haveEdges && !haveCorners && !haveOutlines)
		{
			if (errorMessage)
			{
				*errorMessage = QObject::tr("Nothing to export (no edges, corners or facet outlines found).");
			}
			return false;
		}

		DL_Dxf dxf;
#ifdef _WIN32
		DL_WriterA* dw = dxf.out(filename.toStdWString(), DL_VERSION_R12);
#else
		DL_WriterA* dw = dxf.out(filename.toStdString(), DL_VERSION_R12);
#endif
		if (!dw)
		{
			if (errorMessage)
			{
				*errorMessage = QObject::tr("Could not open '%1' for writing.").arg(filename);
			}
			return false;
		}

		try
		{
			dxf.writeComment(*dw, "qPlaneRelations R13 DXF export");
			dxf.writeHeader(*dw);
			dw->sectionEnd();

			dw->sectionTables();
			dxf.writeVPort(*dw);

			dw->tableLinetypes(3);
			dxf.writeLinetype(*dw, DL_LinetypeData("BYBLOCK", "BYBLOCK", 0, 0, 0.0));
			dxf.writeLinetype(*dw, DL_LinetypeData("BYLAYER", "BYLAYER", 0, 0, 0.0));
			dxf.writeLinetype(*dw, DL_LinetypeData("CONTINUOUS", "Continuous", 0, 0, 0.0));
			dw->tableEnd();

			const int usedLayerCount = 1 /*default layer*/ + (haveEdges ? 1 : 0) + (haveCorners ? 1 : 0) + (haveOutlines ? 1 : 0);
			dw->tableLayers(usedLayerCount);
			dxf.writeLayer(*dw,
			               DL_LayerData("0", 0),
			               DL_Attributes(std::string(""), DL_Codes::black, 100, "CONTINUOUS", 1.0));
			if (haveEdges)
			{
				writeLayerDef(dxf, *dw, kEdgesLayer, DL_Codes::green, 30.0);
			}
			if (haveCorners)
			{
				writeLayerDef(dxf, *dw, kCornersLayer, DL_Codes::red, 30.0);
			}
			if (haveOutlines)
			{
				writeLayerDef(dxf, *dw, kOutlinesLayer, DL_Codes::magenta, 30.0);
			}
			dw->tableEnd();

			dw->tableStyle(1);
			dxf.writeStyle(*dw, DL_StyleData("Standard", 0, 0.0, 0.75, 0.0, 0, 2.5, "txt", ""));
			dw->tableEnd();

			dxf.writeView(*dw);
			dxf.writeUcs(*dw);

			dw->tableAppid(1);
			dw->tableAppidEntry(0x12);
			dw->dxfString(2, "ACAD");
			dw->dxfInt(70, 0);
			dw->tableEnd();

			dxf.writeDimStyle(*dw, 1, 1, 1, 1, 1);

			dxf.writeBlockRecord(*dw);
			dw->tableEnd();
			dw->sectionEnd();

			dw->sectionBlocks();
			dxf.writeBlock(*dw, DL_BlockData("*Model_Space", 0, 0.0, 0.0, 0.0));
			dxf.writeEndBlock(*dw, "*Model_Space");
			dxf.writeBlock(*dw, DL_BlockData("*Paper_Space", 0, 0.0, 0.0, 0.0));
			dxf.writeEndBlock(*dw, "*Paper_Space");
			dxf.writeBlock(*dw, DL_BlockData("*Paper_Space0", 0, 0.0, 0.0, 0.0));
			dxf.writeEndBlock(*dw, "*Paper_Space0");
			dw->sectionEnd();

			dw->sectionEntities();

			// EDGES: open 3D polylines.
			for (const DxfCsvBuilder::ExportEdge& edge : edges)
			{
				dxf.writePolyline(*dw,
				                  DL_PolylineData(2, 0, 0, 8 /*3D polyline*/),
				                  DL_Attributes(kEdgesLayer, DL_Codes::bylayer, -1, "BYLAYER", 1.0));
				dxf.writeVertex(*dw, DL_VertexData(edge.start.x, edge.start.y, edge.start.z));
				dxf.writeVertex(*dw, DL_VertexData(edge.end.x, edge.end.y, edge.end.z));
				dxf.writePolylineEnd(*dw);
			}

			// CORNERS: point entities.
			for (const DxfCsvBuilder::ExportCorner& corner : corners)
			{
				dxf.writePoint(*dw,
				               DL_PointData(corner.position.x, corner.position.y, corner.position.z),
				               DL_Attributes(kCornersLayer, DL_Codes::bylayer, -1, "BYLAYER", 1.0));
			}

			// OUTLINES: closed 3D polylines, one per facet boundary.
			for (const PlanarSurface* facet : validFacets)
			{
				dxf.writePolyline(*dw,
				                  DL_PolylineData(static_cast<int>(facet->boundary.size()), 0, 0, 1 | 8 /*closed + 3D*/),
				                  DL_Attributes(kOutlinesLayer, DL_Codes::bylayer, -1, "BYLAYER", 1.0));
				for (const CCVector3d& p : facet->boundary)
				{
					dxf.writeVertex(*dw, DL_VertexData(p.x, p.y, p.z));
				}
				dxf.writePolylineEnd(*dw);
			}

			dw->sectionEnd();

			dxf.writeObjects(*dw);
			dxf.writeObjectsEnd(*dw);

			dw->dxfEOF();
			dw->close();
		}
		catch (...)
		{
			delete dw;
			if (errorMessage)
			{
				*errorMessage = QObject::tr("dxflib threw an unexpected exception while writing '%1'.").arg(filename);
			}
			return false;
		}

		delete dw;
		return true;
	}

#else // !CC_DXF_SUPPORT

	bool WriteDxf(const QString&,
	              const std::vector<DxfCsvBuilder::ExportEdge>&,
	              const std::vector<DxfCsvBuilder::ExportCorner>&,
	              const std::vector<PlanarSurface>&,
	              QString* errorMessage)
	{
		if (errorMessage)
		{
			*errorMessage = QObject::tr("DXF export not supported in this build (dxflib not compiled in).");
		}
		return false;
	}

#endif
}
