"""Helper object for Geant4 Geometry conversion."""

from DDSim.Helper.ConfigHelper import ConfigHelper

#: ROOT voxelization in ddsim if neither the user nor the compact file set it
ROOT_VOXELIZATION_DEFAULT = True


class Geometry(ConfigHelper):
  """Configuration for the Detector Construction."""

  def __init__(self):
    super(Geometry, self).__init__()

    self._enableDebugMaterials_EXTRA = {"help": "Print Debug information about Materials"}
    self.enableDebugMaterials = False
    self._enableDebugElements_EXTRA = {"help": "Print Debug information about Elements"}
    self.enableDebugElements = False
    self._enableDebugVolumes_EXTRA = {"help": "Print Debug information about Volumes"}
    self.enableDebugVolumes = False
    self._enableDebugShapes_EXTRA = {"help": "Print Debug information about Shapes"}
    self.enableDebugShapes = False
    self._enableDebugPlacements_EXTRA = {"help": "Print Debug information about Placements"}
    self.enableDebugPlacements = False
    self._enableDebugReflections_EXTRA = {"help": "Print Debug information about Reflections"}
    self.enableDebugReflections = False
    self._enableDebugRegions_EXTRA = {"help": "Print Debug information about Regions"}
    self.enableDebugRegions = False
    self._enableDebugSurfaces_EXTRA = {"help": "Print Debug information about Surfaces"}
    self.enableDebugSurfaces = False
    self._dumpHierachy_EXTRA = {"help": "If larger than 0, the depth up to which detector hierarchy is dumped"}
    self.dumpHierarchy = 0

    self._enablePrintPlacements_EXTRA = {"help": "Print information about placements"}
    self.enablePrintPlacements = False
    self._enablePrintSensitives_EXTRA = {"help": "Print information about Sensitives"}
    self.enablePrintSensitives = False

    self._dumpDGDML_EXTRA = {"help": "If not empty, filename to dump the Geometry as GDML"}
    self.dumpGDML = ""

    self._rootVoxelization = None

    self._regexSDDict = {}

    self._closeProperties()

  @property
  def rootVoxelization(self):
    """ROOT voxelization of the geometry (not used by Geant4): True, False, or None (compact file's setting)"""
    return self._rootVoxelization

  @rootVoxelization.setter
  def rootVoxelization(self, val):
    if val is None or (isinstance(val, str) and val.lower() == "none"):
      self._rootVoxelization = None
      return
    try:
      self._rootVoxelization = ConfigHelper.makeBool(val)
    except RuntimeError:
      raise RuntimeError("malformed input '%s' for geometry.rootVoxelization" % val)

  @property
  def regexSensitiveDetector(self):
    """ The map key is the name of the Detector, and 'Match' is a mandatory elements of the dictionary, other Keys are
        assigned as property to the object. OutputLevel _sets_ the outputlevel of the plugin, so lower numbers mean more
        output from the plugin.

        >>> SIM.geometry.regexSensitiveDetector['DRcalo'] = {
                                                   'Match': ['(core|clad)'],
                                                   'OutputLevel': 3,
                                                  }
    """
    return self._regexSDDict

  @regexSensitiveDetector.setter
  def regexSensitiveDetector(self, val):
    if isinstance(val, dict):
      self._regexSDDict = val
      return
    raise RuntimeError(f"Unsupported type for regexSensitiveDetector: {val!r}")

  def constructGeometry(self, kernel, geant4, geoPrintLevel=2):
    """Construct Geant4 geometry.

    Adds Geant4DetectorGeometryConstruction with all debug/print flags.
    The caller is responsible for inserting regex-based sensitive detector
    constructions and Geant4DetectorSensitivesConstruction.
    """
    seq, act = geant4.addDetectorConstruction('Geant4DetectorGeometryConstruction/ConstructGeo')
    act.DebugMaterials = self.enableDebugMaterials
    act.DebugElements = self.enableDebugElements
    act.DebugVolumes = self.enableDebugVolumes
    act.DebugShapes = self.enableDebugShapes
    act.DebugPlacements = self.enableDebugPlacements
    act.DebugReflections = self.enableDebugReflections
    act.DebugRegions = self.enableDebugRegions
    act.DebugSurfaces = self.enableDebugSurfaces
    act.PrintPlacements = self.enablePrintPlacements
    act.PrintSensitives = self.enablePrintSensitives
    act.GeoInfoPrintLevel = geoPrintLevel
    act.DumpHierarchy = self.dumpHierarchy
    act.DumpGDML = self.dumpGDML
