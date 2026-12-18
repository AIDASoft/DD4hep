#!/usr/bin/env python3
"""
Compare two DD4hep simulation output files for equivalence.

This script validates that single-threaded and multi-threaded simulations
produce identical physics results by comparing:
- Event counts
- Hit collection sizes
- Hit positions and energies
- MCParticle properties
"""

import argparse
import ast
import re
import sys

try:
    import ROOT
except ImportError:
    print("ERROR: ROOT/PyROOT not available")
    sys.exit(1)

try:
    from podio.reading import get_reader
except ImportError:
    get_reader = None

# Load the DDG4 dictionary so ROOT can read DD4hep-native output files.
# This is a no-op when only EDM4hep output is used.
for lib in ("libDDG4", "libDDG4Plugins"):
    if ROOT.gSystem.Load(lib) < 0:
        print(f"WARNING: Failed to load {lib} - DD4hep-native branches may not be readable")


def open_files(file1_path, file2_path):

    f1 = ROOT.TFile.Open(file1_path, "READ")
    f2 = ROOT.TFile.Open(file2_path, "READ")

    if not f1 or f1.IsZombie():
        print(f"Could not open file: {file1_path}")
        return False, None, None
    if not f2 or f2.IsZombie():
        print(f"Could not open file: {file2_path}")
        return False, None, None

    return True, f1, f2


def _coord(v, attr):
    """Get a coordinate from a vector, handling both attributes and callables."""
    val = getattr(v, attr)
    return val() if callable(val) else val


def compare_vectors(v1, v2, tolerance, description=""):
    """Compare two 3-vectors component by component."""
    # Try lowercase attributes first (plain structs), then uppercase methods (ROOT math types)
    for x_attr, y_attr, z_attr in (('x', 'y', 'z'), ('X', 'Y', 'Z')):
        if hasattr(v1, x_attr) and hasattr(v2, x_attr):
            try:
                x1, x2 = _coord(v1, x_attr), _coord(v2, x_attr)
                y1, y2 = _coord(v1, y_attr), _coord(v2, y_attr)
                z1, z2 = _coord(v1, z_attr), _coord(v2, z_attr)
                if abs(x1 - x2) > tolerance or abs(y1 - y2) > tolerance or abs(z1 - z2) > tolerance:
                    print(f"  {description} mismatch: ({x1}, {y1}, {z1}) vs ({x2}, {y2}, {z2})")
                    return False
                return True
            except Exception:
                continue
    print(f"WARNING: {description} skipped: vector type has no recognised coordinate attributes")
    return True


def _read_g4event_ids(tree):
    """Return list of G4EventIDs indexed by entry number, or None if not available."""
    id_tree = tree.GetDirectory().Get("G4EventIDs")
    if not id_tree:
        return None
    ids = []
    for i in range(id_tree.GetEntries()):
        id_tree.GetEntry(i)
        ids.append(int(id_tree.G4EventID))
    return ids


def _get_event_id(tree, entry_idx):
    """Get event ID from a tree entry (EDM4hep EventHeader). Returns None if not available."""
    tree.GetEntry(entry_idx)
    try:
        if hasattr(tree, 'EventHeader') and tree.EventHeader.size() > 0:
            hdr = tree.EventHeader[0]
            if hasattr(hdr, 'getEventNumber'):
                return hdr.getEventNumber()
            if hasattr(hdr, 'eventNumber'):
                return hdr.eventNumber
    except Exception:
        pass
    return None


def compare_elements(elem1, elem2, tolerance, desc):
    """Compare the common properties of two hits or particles. Returns True if they match."""
    match = True

    # Compare common EDM4hep properties
    # Check for position (SimTrackerHit, CalorimeterHit, etc.)
    if hasattr(elem1, 'getPosition'):
        pos1 = elem1.getPosition()
        pos2 = elem2.getPosition()
        if not compare_vectors(pos1, pos2, tolerance, f"{desc} position"):
            match = False
    elif hasattr(elem1, 'position'):
        pos1 = elem1.position
        pos2 = elem2.position
        if not compare_vectors(pos1, pos2, tolerance, f"{desc} position"):
            match = False

    # Check for energy/EDep
    if hasattr(elem1, 'getEDep'):
        e1 = elem1.getEDep()
        e2 = elem2.getEDep()
        if abs(e1 - e2) > tolerance:
            print(f"{desc} EDep: {e1} != {e2}")
            match = False
    elif hasattr(elem1, 'EDep'):
        if abs(elem1.EDep - elem2.EDep) > tolerance:
            print(f"{desc} EDep: {elem1.EDep} != {elem2.EDep}")
            match = False
    elif hasattr(elem1, 'energyDeposit'):
        if abs(elem1.energyDeposit - elem2.energyDeposit) > tolerance:
            print(f"{desc} energyDeposit: "
                  f"{elem1.energyDeposit} != {elem2.energyDeposit}")
            match = False
    elif hasattr(elem1, 'getEnergy'):
        e1 = elem1.getEnergy()
        e2 = elem2.getEnergy()
        if abs(e1 - e2) > tolerance:
            print(f"{desc} Energy: {e1} != {e2}")
            match = False
    elif hasattr(elem1, 'energy'):
        if abs(elem1.energy - elem2.energy) > tolerance:
            print(f"{desc} energy: {elem1.energy} != {elem2.energy}")
            match = False

    # Check for momentum (MCParticle)
    if hasattr(elem1, 'getMomentum'):
        mom1 = elem1.getMomentum()
        mom2 = elem2.getMomentum()
        if not compare_vectors(mom1, mom2, tolerance, f"{desc} momentum"):
            match = False
    elif hasattr(elem1, 'momentum'):
        if not compare_vectors(elem1.momentum, elem2.momentum, tolerance, f"{desc} momentum"):
            match = False

    # Check for vertex (MCParticle)
    if hasattr(elem1, 'getVertex'):
        vtx1 = elem1.getVertex()
        vtx2 = elem2.getVertex()
        if not compare_vectors(vtx1, vtx2, tolerance, f"{desc} vertex"):
            match = False
    elif hasattr(elem1, 'vertex'):
        if not compare_vectors(elem1.vertex, elem2.vertex, tolerance, f"{desc} vertex"):
            match = False

    # Check for time
    if hasattr(elem1, 'getTime'):
        t1_val = elem1.getTime()
        t2_val = elem2.getTime()
        if abs(t1_val - t2_val) > tolerance:
            print(f"{desc} time: {t1_val} != {t2_val}")
            match = False
    elif hasattr(elem1, 'time'):
        if abs(elem1.time - elem2.time) > tolerance:
            print(f"{desc} time: {elem1.time} != {elem2.time}")
            match = False

    # Check for PDG (MCParticle)
    if hasattr(elem1, 'getPDG'):
        pdg1 = elem1.getPDG()
        pdg2 = elem2.getPDG()
        if pdg1 != pdg2:
            print(f"{desc} PDG: {pdg1} != {pdg2}")
            match = False
    elif hasattr(elem1, 'PDG'):
        if elem1.PDG != elem2.PDG:
            print(f"{desc} PDG: {elem1.PDG} != {elem2.PDG}")
            match = False

    # Check for cellID (tracker/calo hits)
    if hasattr(elem1, 'getCellID'):
        cell1 = elem1.getCellID()
        cell2 = elem2.getCellID()
        if cell1 != cell2:
            print(f"{desc} cellID: {cell1} != {cell2}")
            match = False
    elif hasattr(elem1, 'cellID'):
        if elem1.cellID != elem2.cellID:
            print(f"{desc} cellID: {elem1.cellID} != {elem2.cellID}")
            match = False

    return match


def compare_hit_collections(f1, f2, tolerance=1e-9, tree_name='EVENT'):
    """Compare hit collections between two ROOT files."""

    # Get trees - try common tree names
    t1 = f1.Get(tree_name)
    if not t1:
        # Try common alternative names
        for name in ['events', 'EVENT', 'Events']:
            t1 = f1.Get(name)
            if t1:
                tree_name = name
                break
        if not t1:
            # Try to find any TTree
            for key in f1.GetListOfKeys():
                obj = key.ReadObj()
                if obj.InheritsFrom("TTree") and 'event' in key.GetName().lower():
                    t1 = obj
                    tree_name = key.GetName()
                    break

    t2 = f2.Get(tree_name)

    if not t1:
        print(f"ERROR: Cannot find tree in {f1}")
        return False
    if not t2:
        print(f"ERROR: Cannot find tree {tree_name} in {f2}")
        return False

    n_entries = t1.GetEntries()
    if n_entries != t2.GetEntries():
        print(f"ERROR: Different number of entries: {n_entries} vs {t2.GetEntries()}")
        return False

    print(f"Comparing {f1} vs {f2}")
    print(f"Tree: {tree_name}, Entries: {n_entries}")

    # Get list of branches (collections)
    branches1 = set(b.GetName() for b in t1.GetListOfBranches())
    branches2 = set(b.GetName() for b in t2.GetListOfBranches())

    if branches1 != branches2:
        print("WARNING: Different branches")
        print(f"  Only in file1: {branches1 - branches2}")
        print(f"  Only in file2: {branches2 - branches1}")
        # Continue with common branches
        branches = branches1 & branches2
    else:
        branches = branches1

    # Build event ID index for file2 to handle out-of-order events in MT mode.
    # Try G4EventIDs companion tree (DD4hep native), then EDM4hep EventHeader.
    print("Building event ID index for file2...")
    ids2 = _read_g4event_ids(t2)
    if ids2:
        event_id_map = {eid: i for i, eid in enumerate(ids2)}
    else:
        event_id_map = {}
        for i in range(n_entries):
            eid = _get_event_id(t2, i)
            if eid is not None:
                event_id_map[eid] = i

    use_event_id_matching = len(event_id_map) == n_entries
    if use_event_id_matching:
        print(f"Using event ID matching ({len(event_id_map)} events indexed)")
    else:
        print("WARNING: Could not build event ID index, using sequential comparison")
        print("This may fail if events are in different orders!")

    mismatches = 0
    total_comparisons = 0
    total_elements = 0

    # Track which collections we've seen to report
    collection_types = set()

    # Branches to skip
    skip_branches = {'EventHeader'}

    ids1 = _read_g4event_ids(t1)

    for i in range(n_entries):
        t1.GetEntry(i)
        event_id = i  # default for reporting

        if use_event_id_matching:
            eid1 = ids1[i] if ids1 else _get_event_id(t1, i)
            if eid1 is None:
                print(f"ERROR: Could not get event ID from entry {i} in file1")
                mismatches += 1
                continue
            if eid1 not in event_id_map:
                print(f"ERROR: Event ID {eid1} from file1 not found in file2")
                mismatches += 1
                continue
            event_id = eid1
            t1.GetEntry(i)
            t2.GetEntry(event_id_map[eid1])
        else:
            t2.GetEntry(i)

        for branch_name in sorted(branches):
            if branch_name.startswith('_') or 'objIdx' in branch_name or branch_name in skip_branches:
                continue

            try:
                # Get the collection objects from the tree
                coll1 = getattr(t1, branch_name, None)
                coll2 = getattr(t2, branch_name, None)

                if coll1 is None or coll2 is None:
                    continue

                # Check if it's a collection (has size())
                if not hasattr(coll1, 'size'):
                    # Scalar branch - compare directly
                    if hasattr(coll1, 'value') and hasattr(coll2, 'value'):
                        if abs(coll1.value - coll2.value) > tolerance:
                            print(f"Event {event_id}, {branch_name}: {coll1.value} != {coll2.value}")
                            mismatches += 1
                        total_comparisons += 1
                    continue

                # Compare collection sizes
                size1 = coll1.size()
                size2 = coll2.size()

                if size1 != size2:
                    print(f"Event {event_id}, {branch_name}: size mismatch {size1} != {size2}")
                    mismatches += 1
                    continue

                total_comparisons += 1
                collection_types.add(branch_name)

                # Compare collection elements
                for j in range(size1):
                    total_elements += 1
                    if not compare_elements(coll1[j], coll2[j], tolerance, f"Event {event_id}, {branch_name}[{j}]"):
                        mismatches += 1

            except Exception as e:
                print(f"Event {event_id}, branch {branch_name}: comparison error: {e}")
                import traceback
                traceback.print_exc()
                mismatches += 1

    print(f"Performed {total_comparisons} comparisons on {total_elements} elements")
    print(f"Collections compared: {', '.join(sorted(collection_types))}")

    if mismatches > 0:
        print(f"FAILURE: {mismatches} mismatches found")
        return False

    print("SUCCESS: Files are equivalent within tolerance")
    return True


def is_podio_file(tfile):
    """Whether the file was written by podio (e.g. EDM4hep output), independently of TTree or RNTuple."""
    return bool(tfile.GetKey("podio_metadata"))


def _podio_event_number(frame):
    """Get the event number from the EventHeader of a podio frame. Returns None if not available."""
    if "EventHeader" not in frame.getAvailableCollections():
        return None
    headers = frame.get("EventHeader")
    if headers.size() == 0:
        return None
    return headers[0].getEventNumber()


def compare_podio_events(reader1, reader2, file1, file2, tolerance=1e-9):
    """Compare the collections in the events of two podio files."""
    events1 = reader1.get("events")
    events2 = reader2.get("events")

    n_entries = len(events1)
    if n_entries != len(events2):
        print(f"ERROR: Different number of events: {n_entries} vs {len(events2)}")
        return False

    print(f"Comparing {file1} vs {file2}")
    print(f"Category: events, Entries: {n_entries}")

    # Build event ID index for file2 to handle out-of-order events in MT mode.
    print("Building event ID index for file2...")
    event_id_map = {}
    for i in range(n_entries):
        frame2 = events2[i]
        eid = _podio_event_number(frame2)
        if eid is not None:
            event_id_map[eid] = i

    use_event_id_matching = len(event_id_map) == n_entries
    if use_event_id_matching:
        print(f"Using event ID matching ({len(event_id_map)} events indexed)")
    else:
        print("WARNING: Could not build event ID index, using sequential comparison")
        print("This may fail if events are in different orders!")

    mismatches = 0
    total_comparisons = 0
    total_elements = 0
    collection_types = set()
    skip_collections = {'EventHeader'}

    for i in range(n_entries):
        # The frames own the collections, so they have to be kept alive while comparing
        frame1 = events1[i]
        event_id = i

        if use_event_id_matching:
            eid1 = _podio_event_number(frame1)
            if eid1 is None:
                print(f"ERROR: Could not get event ID from entry {i} in file1")
                mismatches += 1
                continue
            if eid1 not in event_id_map:
                print(f"ERROR: Event ID {eid1} from file1 not found in file2")
                mismatches += 1
                continue
            event_id = eid1
            frame2 = events2[event_id_map[eid1]]
        else:
            frame2 = events2[i]

        collections1 = set(frame1.getAvailableCollections())
        collections2 = set(frame2.getAvailableCollections())
        if collections1 != collections2:
            print(f"Event {event_id}: different collections")
            print(f"  Only in file1: {collections1 - collections2}")
            print(f"  Only in file2: {collections2 - collections1}")
            mismatches += 1

        for name in sorted((collections1 & collections2) - skip_collections):
            coll1 = frame1.get(name)
            coll2 = frame2.get(name)

            size1 = coll1.size()
            size2 = coll2.size()
            if size1 != size2:
                print(f"Event {event_id}, {name}: size mismatch {size1} != {size2}")
                mismatches += 1
                continue

            total_comparisons += 1
            collection_types.add(name)

            for j in range(size1):
                total_elements += 1
                if not compare_elements(coll1[j], coll2[j], tolerance, f"Event {event_id}, {name}[{j}]"):
                    mismatches += 1

    print(f"Performed {total_comparisons} comparisons on {total_elements} elements")
    print(f"Collections compared: {', '.join(sorted(collection_types))}")

    if mismatches > 0:
        print(f"FAILURE: {mismatches} mismatches found")
        return False

    print("SUCCESS: Files are equivalent within tolerance")
    return True


# Parameters that are expected to differ between two simulation runs
IGNORED_PARAMETERS = {"CommandLine", "DateUTC", "_argv", "numberOfThreads", "outputFile"}

# Representation of python objects (contains a memory address), optionally as an entry of a dict
_PY_OBJECT_RE = re.compile(r"(, )?('\w+': )?<[^<>]* object at 0x[0-9a-f]+>")


def _normalize(value):
    """Remove the representations of python objects and the order of the elements of python sets,
    which differ between runs"""
    if not isinstance(value, str):
        return value
    value = _PY_OBJECT_RE.sub("", value)
    if value.startswith("{") and value.endswith("}"):
        try:
            parsed = ast.literal_eval(value)
        except (ValueError, SyntaxError, TypeError):
            return value
        if isinstance(parsed, set):
            return parsed
    return value


def _podio_parameters(frame):
    """Get all the parameters of a frame as a dict {(name, type): value}."""
    return {(name, par_type): frame.get_parameter(name, as_type=par_type)
            for name in frame.parameters if name not in IGNORED_PARAMETERS
            for par_type in frame.get_param_info(name)}


def compare_podio_metadata_and_runs(reader1, reader2):
    """Compare the parameters stored in the 'metadata' and 'runs' categories of two podio files.

    Returns True if identical, False otherwise.
    """
    is_identical = True

    for category in ("metadata", "runs"):
        in1 = category in reader1.categories
        in2 = category in reader2.categories
        if not in1 and not in2:
            continue
        if in1 != in2:
            print(f"[{category}] Category present in one file but missing in the other.")
            is_identical = False
            continue

        frames1 = reader1.get(category)
        frames2 = reader2.get(category)
        if len(frames1) != len(frames2):
            print(f"[{category}] Entry count mismatch: {len(frames1)} vs {len(frames2)}")
            is_identical = False
            continue

        for i in range(len(frames1)):
            params1 = _podio_parameters(frames1[i])
            params2 = _podio_parameters(frames2[i])
            for key in sorted(params1.keys() | params2.keys()):
                val1 = params1.get(key)
                val2 = params2.get(key)
                if _normalize(val1) != _normalize(val2):
                    print(f"[{category}] Entry {i}, parameter '{key[0]}' ({key[1]}) mismatch: {val1} vs {val2}")
                    is_identical = False

    if is_identical:
        print("SUCCESS: metadata and runs parameters are identical")
    else:
        print("FAILURE: metadata and runs parameters differ")
    return is_identical


def main():
    parser = argparse.ArgumentParser(description='Compare DD4hep simulation outputs')
    parser.add_argument('file1', help='First ROOT file (reference, typically ST)')
    parser.add_argument('file2', help='Second ROOT file (test, typically MT)')
    parser.add_argument('--tolerance', type=float, default=1e-9,
                        help='Numerical comparison tolerance')
    parser.add_argument('--tree', default='EVENT',
                        help='Tree name to compare')

    args = parser.parse_args()

    success, f1, f2, = open_files(args.file1, args.file2)
    if not success:
        print("Failed to open both files")
        return 0

    podio_files = is_podio_file(f1) and is_podio_file(f2)
    if not podio_files:
        success = compare_hit_collections(f1, f2, args.tolerance, args.tree)

    f1.Close()
    f2.Close()

    if podio_files:
        if get_reader is None:
            print("ERROR: podio is not available to read the files")
            return 1
        reader1 = get_reader(args.file1)
        reader2 = get_reader(args.file2)
        success1 = compare_podio_events(reader1, reader2, args.file1, args.file2, args.tolerance)
        success2 = compare_podio_metadata_and_runs(reader1, reader2)
        success = success1 and success2

    return 0 if success else 1


if __name__ == '__main__':
    sys.exit(main())
