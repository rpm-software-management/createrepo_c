/* createrepo_c - Library of routines for manipulation with repodata
 * Copyright (C) 2013  Tomas Mlcoch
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

#include <Python.h>
#include <assert.h>
#include <stddef.h>

#include "compression_wrapper-py.h"
#include "exception-py.h"
#include "contentstat-py.h"
#include "typeconversion.h"
#include "modulestate.h"

/*
 * Module functions
 */

PyObject *
py_compression_suffix(G_GNUC_UNUSED PyObject *self, PyObject *args)
{
    int type;

    if (!PyArg_ParseTuple(args, "i:py_compression_suffix", &type))
        return NULL;

    return PyUnicodeOrNone_FromString(cr_compression_suffix(type));
}

PyObject *
py_detect_compression(PyObject *self, PyObject *args)
{
    long type;
    char *filename;
    GError *tmp_err = NULL;

    if (!PyArg_ParseTuple(args, "s:py_detect_compression", &filename))
        return NULL;

    type = cr_detect_compression(filename, &tmp_err);
    if (tmp_err) {
        nice_exception((PyObject *)self, &tmp_err, NULL);
        return NULL;
    }

    return PyLong_FromLong(type);
}

PyObject *
py_compression_type(G_GNUC_UNUSED PyObject *self, PyObject *args)
{
    char *name;

    if (!PyArg_ParseTuple(args, "z:py_compression_type", &name))
        return NULL;

    return PyLong_FromLong((long) cr_compression_type(name));
}

/*
 * CrFile object
 */

typedef struct {
    PyObject_HEAD
    CR_FILE *f;
    PyObject *py_stat;
} _CrFileObject;

static PyObject * py_close(_CrFileObject *self, void *nothing);

int
CrFileObject_Check(PyObject *o)
{
    cr_module_state *state = get_cr_module_state_from_object(o);
    if (!state) {
        /* TypeError signals no matching extension type; propagate other errors. */
        if (PyErr_ExceptionMatches(PyExc_TypeError)) {
            PyErr_Clear();
            return 0;
        }
        return -1;
    }
    return PyObject_TypeCheck(o, state->CrFile_Type);
}

static int
check_CrFileStatus(const _CrFileObject *self)
{
    assert(self != NULL);
    if (self->f == NULL) {
        set_cr_error((PyObject *)self,
            "Improper createrepo_c CrFile object (Already closed file?).");
        return -1;
    }
    return 0;
}

/* Function on the type */

static PyObject *
crfile_new(PyTypeObject *type,
           PyObject *args,
           PyObject *kwds)
{
    _CrFileObject *self = (_CrFileObject *)PyType_GenericNew(type, args, kwds);
    if (self) {
        self->f = NULL;
        self->py_stat = NULL;
    }
    return (PyObject *)self;
}

static int
crfile_init(_CrFileObject *self, PyObject *args, G_GNUC_UNUSED PyObject *kwds)
{
    char *path;
    int mode, comtype;
    GError *err = NULL;
    PyObject *py_stat, *ret;
    cr_ContentStat *stat;

    if (!PyArg_ParseTuple(args, "siiO|:crfile_init",
                          &path, &mode, &comtype, &py_stat))
        return -1;

    /* Check arguments */

    if (mode != CR_CW_MODE_READ && mode != CR_CW_MODE_WRITE) {
        PyErr_SetString(PyExc_ValueError, "Bad open mode");
        return -1;
    }

    if (comtype < 0 || comtype >= CR_CW_COMPRESSION_SENTINEL) {
        PyErr_SetString(PyExc_ValueError, "Unknown compression type");
        return -1;
    }

    cr_module_state *state = get_cr_module_state_from_object((PyObject *)self);
    if (!state)
        return -1;
    if (py_stat == Py_None) {
        stat = NULL;
    } else if (PyObject_TypeCheck(py_stat, state->ContentStat_Type)) {
        stat = ContentStat_FromPyObject(py_stat);
        if (!stat && PyErr_Occurred())
            return -1;
    } else {
        PyErr_SetString(PyExc_TypeError, "Use ContentStat or None");
        return -1;
    }

    /* Free all previous resources when reinitialization */
    ret = py_close(self, NULL);
    Py_XDECREF(ret);
    Py_XDECREF(self->py_stat);
    self->py_stat = NULL;
    if (ret == NULL) {
        // Error encountered!
        return -1;
    }

    /* Init */
    self->f = cr_sopen(path, mode, comtype, stat, &err);
    if (err) {
        nice_exception((PyObject *)self, &err, "CrFile %s init failed: ", path);
        return -1;
    }

    self->py_stat = py_stat;
    Py_XINCREF(py_stat);

    return 0;
}

static int
crfile_traverse(PyObject *op, visitproc visit, void *arg)
{
    _CrFileObject *self = (_CrFileObject *)op;
    Py_VISIT(Py_TYPE(op));
    Py_VISIT(self->py_stat);
    return 0;
}

static void
crfile_dealloc(_CrFileObject *self)
{
    PyObject_GC_UnTrack(self);
    cr_close(self->f, NULL);
    Py_XDECREF(self->py_stat);
    PyTypeObject *tp = Py_TYPE((PyObject *)self);
    freefunc free_func = PyType_GetSlot(tp, Py_tp_free);
    free_func(self);
    Py_DECREF(tp);
}

static PyObject *
crfile_repr(_CrFileObject *self)
{
    char *mode;

    switch (self->f->mode) {
        case CR_CW_MODE_READ:
            mode = "Read mode";
            break;
        case CR_CW_MODE_WRITE:
            mode = "Write mode";
            break;
        default:
            mode = "Unknown mode";
    }

    return PyUnicode_FromFormat("<createrepo_c.CrFile %s object>", mode);
}

/* CrFile methods */

PyDoc_STRVAR(write__doc__,
"write(data) -> None\n\n"
"Write UTF-8 text or a C-contiguous bytes-like object to the file.");

static PyObject *
py_write(_CrFileObject *self, PyObject *args)
{
    Py_buffer data;
    GError *tmp_err = NULL;

    if (!PyArg_ParseTuple(args, "s*:write", &data))
        return NULL;

    if (check_CrFileStatus(self)) {
        PyBuffer_Release(&data);
        return NULL;
    }

    cr_write(self->f, data.buf, data.len, &tmp_err);
    PyBuffer_Release(&data);
    if (tmp_err) {
        nice_exception((PyObject *)self, &tmp_err, NULL);
        return NULL;
    }

    Py_RETURN_NONE;
}

PyDoc_STRVAR(close__doc__,
"close() -> None\n\n"
"Close the file");

static PyObject *
py_close(_CrFileObject *self, G_GNUC_UNUSED void *nothing)
{
    GError *tmp_err = NULL;

    if (self->f) {
        cr_close(self->f, &tmp_err);
        self->f = NULL;
    }

    Py_XDECREF(self->py_stat);
    self->py_stat = NULL;

    if (tmp_err) {
        nice_exception((PyObject *)self, &tmp_err, "Close error: ");
        return NULL;
    }

    Py_RETURN_NONE;
}

static struct PyMethodDef crfile_methods[] = {
    {"write", (PyCFunction)py_write, METH_VARARGS, write__doc__},
    {"close", (PyCFunction)py_close, METH_NOARGS, close__doc__},
    {NULL, NULL, 0, NULL} /* sentinel */
};

static PyType_Slot CrFile_Type_slots[] = {
    {Py_tp_traverse, crfile_traverse},
    {Py_tp_dealloc, (destructor) crfile_dealloc},
    {Py_tp_repr, (reprfunc) crfile_repr},
    {Py_tp_doc, (void *) "CrFile object"},
    {Py_tp_iter, PyObject_SelfIter},
    {Py_tp_methods, crfile_methods},
    {Py_tp_init, (initproc) crfile_init},
    {Py_tp_new, crfile_new},
    {0, NULL}
};

PyType_Spec CrFile_Type_spec = {
    .name = "createrepo_c.CrFile",
    .basicsize = sizeof(_CrFileObject),
    .flags = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE | Py_TPFLAGS_HAVE_GC | Py_TPFLAGS_IMMUTABLETYPE,
    .slots = CrFile_Type_slots,
};
