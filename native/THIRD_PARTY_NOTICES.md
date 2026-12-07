# Third-party notices

This application dynamically links Qt 6.8.3, including Qt PDF, from The Qt Company Ltd. and other contributors. Qt is available under the GNU Lesser General Public License version 3 and other licensing options; see the accompanying license texts and the license files and notices distributed with each Qt component. Qt PDF includes PDFium, copyright the PDFium Authors and other contributors. PDFium and other Qt dependencies have their own licenses; consult the source distribution's third-party license files.

Qt source and third-party notices for the corresponding version:

- https://download.qt.io/archive/qt/6.8/6.8.3/submodules/qtbase-everywhere-src-6.8.3.tar.xz
- https://download.qt.io/archive/qt/6.8/6.8.3/submodules/qtwebengine-everywhere-src-6.8.3.tar.xz
- https://www.qt.io/licensing/open-source-lgpl-obligations

The application uses shared Qt libraries. Compatible modified Qt libraries may be substituted. Build instructions for the application are in README.md and its source is at https://github.com/LightMermaid668/SuperSheets-Music-Native . The binaries are not code-signed or notarized.

The Windows distribution also includes Microsoft Visual C++ Redistributable runtime libraries, copyright Microsoft Corporation, redistributed from the Visual Studio installation used to build the application.

Web synchronization uses libdatachannel 0.25.0 and libjuice, both under the Mozilla Public License 2.0. Their source, including the exact dependency revisions, is available at https://github.com/paullouisageneau/libdatachannel/tree/af4d275e6a61ba3da7ed83dec8d2edb63f51a2bc . The Windows package includes the upstream prebuilt libdatachannel DLL; the macOS package builds it without media support. Both use usrsctp and OpenSSL; the Windows binary also includes libsrtp. License texts are provided in the accompanying licenses directory. plog is also used under the MIT license.
