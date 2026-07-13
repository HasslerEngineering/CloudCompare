#include "../include/DxfCsvBuilder.h"

#include <iomanip>
#include <sstream>

namespace DxfCsvBuilder
{
	namespace
	{
		//! Full round-trip precision, same rationale as qPlaneRelations.cpp's own formatReal()
		//! (duplicated literal on purpose -- this module must stay independent of the Qt-based
		//! plugin translation unit, see this header's own doc comment).
		std::string formatReal(double value)
		{
			std::ostringstream oss;
			oss << std::setprecision(17) << value;
			return oss.str();
		}

		//! RFC 4180 quoting: always quote (facet names routinely contain spaces/parentheses, and
		//! quoting unconditionally is simpler/safer than deciding case-by-case), doubling any
		//! internal quote.
		std::string csvQuote(const std::string& value)
		{
			std::string out;
			out.reserve(value.size() + 2);
			out.push_back('"');
			for (char c : value)
			{
				if (c == '"')
				{
					out.push_back('"');
				}
				out.push_back(c);
			}
			out.push_back('"');
			return out;
		}
	}

	std::string buildFacetCsv(const std::vector<PlanarSurface>& facets)
	{
		std::ostringstream out;
		out << "Name,SupportX,SupportY,SupportZ,NormalX,NormalY,NormalZ,A,B,C,D,PointCount,Points(X,Y,Z...)\n";

		for (const PlanarSurface& facet : facets)
		{
			if (facet.boundary.size() < 3)
			{
				continue; // R13: nothing meaningful to export
			}

			const CCVector3d& support = facet.boundary.front();
			// R13/V50c: d recomputed against the support point actually being written here, so
			// the row is self-consistent regardless of which coordinate frame the caller's
			// PlanarSurface::d was originally computed in.
			const double d = facet.normal.dot(support);

			out << csvQuote(facet.sourceName) << ','
			    << formatReal(support.x) << ',' << formatReal(support.y) << ',' << formatReal(support.z) << ','
			    << formatReal(facet.normal.x) << ',' << formatReal(facet.normal.y) << ',' << formatReal(facet.normal.z) << ','
			    << formatReal(facet.normal.x) << ',' << formatReal(facet.normal.y) << ',' << formatReal(facet.normal.z) << ','
			    << formatReal(d) << ','
			    << facet.boundary.size();

			for (const CCVector3d& p : facet.boundary)
			{
				out << ',' << formatReal(p.x) << ',' << formatReal(p.y) << ',' << formatReal(p.z);
			}
			out << '\n';
		}

		return out.str();
	}

	std::string buildHoleCsv(const std::vector<ExportHole>& holes)
	{
		std::ostringstream out;
		out << "Name,FacetName,FacetUniqueID,CenterX,CenterY,CenterZ,Diameter,NormalX,NormalY,NormalZ\n";

		for (const ExportHole& hole : holes)
		{
			out << csvQuote(hole.name) << ','
			    << csvQuote(hole.facetName) << ','
			    << hole.facetUniqueId << ','
			    << formatReal(hole.center.x) << ',' << formatReal(hole.center.y) << ',' << formatReal(hole.center.z) << ','
			    << formatReal(hole.diameter) << ','
			    << formatReal(hole.normal.x) << ',' << formatReal(hole.normal.y) << ',' << formatReal(hole.normal.z)
			    << '\n';
		}

		return out.str();
	}
}
