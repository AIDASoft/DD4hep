"""Helper object for random number generator objects"""

from DDSim.Helper.ConfigHelper import ConfigHelper
import random
import logging
import threading

logger = logging.getLogger(__name__)

# Global counter with lock for thread-safe unique ID generation for Geant4Random
_random_counter = 0
_random_counter_lock = threading.Lock()

# name of the Geant4EventSeed run action
EVENT_SEEDER_NAME = 'EventSeeder'


def _get_random_id():
  """Get a globally unique ID for Geant4Random across all threads"""
  global _random_counter
  with _random_counter_lock:
    current_id = _random_counter
    _random_counter += 1
    return current_id


class Random (ConfigHelper):
  """Properties for the random number generator"""

  def __init__(self):
    super(Random, self).__init__()
    self.seed = None
    self.type = None
    self.luxury = 1
    self.replace_gRandom = True
    self.file = None
    self._random = None
    self._eventseeds = []
    self._worker_randoms = []

    self._enableEventSeed_EXTRA = {'help': "If True, calculate random seed for each event based"
                                           "on eventID and runID\nAllows reproducibility even when"
                                           "SkippingEvents"}
    self.enableEventSeed = False
    self._closeProperties()

  def initialize(self, DDG4, kernel, output):
    """ initialize the random generator

    :param DDG4: DDG4 module
    :param kernel: Geant4 kernel
    :param int output: output level
    :returns: Geant4Random instance
    """
    if self._random:
      return self._random
    self._random = DDG4.Action(kernel, 'Geant4Random/R1')

    if self.seed is None:
      # System provided random source, truely random according to documentation
      self.seed = random.SystemRandom().randint(0, 2**31 - 1)
      logger.info("Choosing random seed for you: %s", self.seed)
    else:
      # Ensure seed is an integer (may be string from command line)
      self.seed = int(self.seed)

    self._random.Seed = self.seed
    self._random.Luxury = self.luxury

    if self.type is not None:
      self._random.Type = self.type

    self._random.initialize()

    # EventSeeder initialization is deferred to setupEventSeeder()
    # which is called during worker initialization in MT mode
    # or can be called immediately in ST mode

    # Needs to be called after initilisation
    if output <= 3:
      self._random.showStatus()
    return self._random

  def setupEventSeeder(self, DDG4, kernel):
    """Setup EventSeeder action for per-event random seeding.

    This method should be called during worker initialization in MT mode,
    or after initialize() in ST mode. In MT mode, this is called once per
    worker thread, creating an independent EventSeeder for each worker.

    :param DDG4: DDG4 module
    :param kernel: worker kernel (or the only kernel in ST mode)
    """
    if self.seed is not None and self.enableEventSeed:
      # Use shared=False so the seeder registers on the worker's event/stacking action sequences.
      seeder_name = 'Geant4EventSeed/' + EVENT_SEEDER_NAME
      eventseed = DDG4.RunAction(kernel, seeder_name, shared=False)
      # Explicitly add to run action sequence
      kernel.runAction().add(eventseed)
      self._eventseeds.append(eventseed)  # keep reference alive
      logger.info("EventSeeder added to run action of kernel %s", kernel)
      return eventseed
    return None

  def setupPrimariesSeeder(self, DDG4, kernel, mask):
    """Setup the action seeding the generator actions that follow it for the input with the given mask.

    To be placed after the input, before the actions using random numbers (vertex smearing): it seeds them with
    the event ID set by the input (the number of the event in the file), so that they do not depend on the number
    of threads. The stream of the seed is different for each input, so that inputs whose events have the same
    number get different random numbers, and from those used by the EventSeeder (0 and 1).

    :param DDG4: DDG4 module
    :param kernel: worker kernel (or the only kernel in ST mode)
    :param int mask: mask of the input
    :returns: the Geant4EventSeedPrimaries generator action, or None without event seed
    """
    if self.seed is not None and self.enableEventSeed:
      seeder = DDG4.GeneratorAction(kernel, 'Geant4EventSeedPrimaries/EventSeedPrimaries%d' % mask)
      seeder.EventSeeder = EVENT_SEEDER_NAME
      seeder.Stream = 1 + mask
      return seeder
    return None

  def initializeWorker(self, DDG4, kernel, output):
    """Initialize Geant4Random for a worker thread in MT mode.

    In MT mode, each worker thread needs its own Geant4Random instance.
    We use the same initial seed as the master so that EventSeeder computes
    the same per-event seeds across all workers.

    :param DDG4: DDG4 module
    :param kernel: Worker kernel
    :param int output: output level
    :returns: Geant4Random instance for this worker
    """
    # Create a Geant4Random wrapper for this worker
    random_id = _get_random_id()
    random_name = 'Geant4Random/R_worker_%d' % random_id
    worker_random = DDG4.Action(kernel, random_name)

    # Use the same seed as master so EventSeeder computes identical event seeds
    worker_random.Seed = self.seed
    worker_random.Luxury = self.luxury
    worker_random.Replace_gRandom = self.replace_gRandom

    if self.type is not None:
      worker_random.Type = self.type

    # Initialize the worker's random engine
    worker_random.initialize()

    if output <= 3:
      worker_random.showStatus()

    logger.info("Initialized Geant4Random for worker (thread-local ID %d) with seed %d",
                random_id, self.seed)
    self._worker_randoms.append(worker_random)  # keep reference alive
    return worker_random
