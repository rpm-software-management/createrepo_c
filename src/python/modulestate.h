/* createrepo_c - Library of routines for manipulation with repodata
 * Copyright (C) 2012-2013  Tomas Mlcoch
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301,
 * USA.
 */

#ifndef CR_MODULESTATE_H
#define CR_MODULESTATE_H

#include <Python.h>

typedef struct {
    PyObject *error;
    PyTypeObject *ContentStat_Type;
    PyTypeObject *CrFile_Type;
    PyTypeObject *Metadata_Type;
    PyTypeObject *MetadataLocation_Type;
    PyTypeObject *Package_Type;
    PyTypeObject *PkgIterator_Type;
    PyTypeObject *Repomd_Type;
    PyTypeObject *RepomdRecord_Type;
    PyTypeObject *Sqlite_Type;
    PyTypeObject *UpdateCollection_Type;
    PyTypeObject *UpdateCollectionModule_Type;
    PyTypeObject *UpdateCollectionPackage_Type;
    PyTypeObject *UpdateInfo_Type;
    PyTypeObject *UpdateRecord_Type;
    PyTypeObject *UpdateReference_Type;
    PyTypeObject *XmlFile_Type;
} cr_module_state;

extern struct PyModuleDef createrepo_c_module_def;

static inline cr_module_state *
get_cr_module_state(PyObject *module)
{
    return (cr_module_state *)PyModule_GetState(module);
}

static inline cr_module_state *
get_cr_module_state_from_object(PyObject *object)
{
    /*
     * Once Python 3.13 is the minimum stable ABI, replace this body with:
     *
     * PyObject *module = PyType_GetModuleByDef(Py_TYPE(object), &createrepo_c_module_def);
     * if (!module)
     *     return NULL;
     * return get_cr_module_state(module);
     */
    /* Call type's descriptor directly to bypass custom metaclass attributes. */
    PyObject *type_dict = PyObject_GetAttrString((PyObject *)&PyType_Type, "__dict__");
    if (!type_dict)
        return NULL;
    PyObject *descriptor = PyMapping_GetItemString(type_dict, "__mro__");
    Py_DECREF(type_dict);
    if (!descriptor)
        return NULL;
    PyObject *mro = PyObject_CallMethod(descriptor, "__get__", "O", (PyObject *)Py_TYPE(object));
    Py_DECREF(descriptor);
    if (!mro)
        return NULL;

    if (!PyTuple_Check(mro)) {
        Py_DECREF(mro);
        PyErr_SetString(PyExc_TypeError, "Invalid type MRO");
        return NULL;
    }
    Py_ssize_t size = PyTuple_Size(mro);
    for (Py_ssize_t i = 0; i < size; i++) {
        PyObject *base = PyTuple_GetItem(mro, i);
        if (!PyType_Check(base)) {
            Py_DECREF(mro);
            PyErr_SetString(PyExc_TypeError, "Invalid type in MRO");
            return NULL;
        }
        PyTypeObject *type = (PyTypeObject *)base;
        PyObject *module = PyType_GetModule(type);
        if (!module) {
            /* Types without an associated module raise TypeError and are skipped. */
            if (!PyErr_ExceptionMatches(PyExc_TypeError)) {
                Py_DECREF(mro);
                return NULL;
            }
            PyErr_Clear();
            continue;
        }
        struct PyModuleDef *definition = PyModule_GetDef(module);
        if (!definition && PyErr_Occurred()) {
            Py_DECREF(mro);
            return NULL;
        }
        if (definition == &createrepo_c_module_def) {
            cr_module_state *state = get_cr_module_state(module);
            Py_DECREF(mro);
            return state;
        }
    }
    Py_DECREF(mro);
    PyErr_SetString(PyExc_TypeError, "Object is not a createrepo_c extension type");
    return NULL;
}

static inline cr_module_state *
get_cr_module_state_from_context(PyObject *context)
{
    if (PyModule_Check(context))
        return get_cr_module_state(context);
    return get_cr_module_state_from_object(context);
}

#endif
