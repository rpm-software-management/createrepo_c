import importlib
import sys
import unittest

import createrepo_c

from .fixtures import REPO_01_PRIXML


class TestModuleState(unittest.TestCase):
    def test_reimport_preserves_existing_objects(self):
        original = createrepo_c._createrepo_c
        record = original.UpdateRecord()
        reference = original.UpdateReference()
        info = original.UpdateInfo()
        package = original.Package()
        iterator = original.PkgIterator.__new__(original.PkgIterator)

        class SubRecord(original.UpdateRecord):
            pass

        try:
            del sys.modules[original.__name__]
            replacement = importlib.import_module(original.__name__)

            record.append_reference(reference)
            SubRecord().append_reference(reference)
            info.append(record)
            self.assertIs(type(info.updates[0]), original.UpdateRecord)
            self.assertIs(type(info.updates[0].references[0]), original.UpdateReference)
            self.assertIs(type(package.copy()), original.Package)
            with self.assertRaises(TypeError):
                record.append_reference(replacement.UpdateReference())
            with self.assertRaises(original.CreaterepoCError):
                iterator.is_finished()

            packages = []
            original.xml_parse_primary(REPO_01_PRIXML, None, packages.append, None, 1)
            self.assertTrue(packages)
            self.assertIs(type(packages[0]), original.Package)

            del sys.modules[original.__name__]
            self.assertIs(type(package.copy()), original.Package)
        finally:
            sys.modules[original.__name__] = original
            createrepo_c._createrepo_c = original
