import importlib
import sys
import unittest

import createrepo_c

from .fixtures import REPO_01_PRIXML


class TestModuleState(unittest.TestCase):
    def test_metaclass_cannot_override_module_lookup(self):
        class OverrideAttribute(type):
            def __getattribute__(cls, name):
                if name == "__mro__":
                    raise MemoryError("metaclass intercepted __mro__")
                return super().__getattribute__(name)

        class OverrideDescriptor(type):
            @property
            def __mro__(cls):
                raise RuntimeError("metaclass replaced __mro__")

        class Package(createrepo_c.Package, metaclass=OverrideAttribute):
            pass

        class Record(createrepo_c.UpdateRecord, metaclass=OverrideDescriptor):
            pass

        self.assertIn("<package", createrepo_c.xml_dump_primary(Package()))
        record = Record()
        record.append_reference(createrepo_c.UpdateReference())
        self.assertEqual(len(record.references), 1)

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
