import os
import re
import sys
import uuid
import xml.etree.ElementTree as ET
from pathlib import Path

HEADER_EXTS = {".h", ".hpp", ".inl"}
SOURCE_EXTS = {".c", ".cc", ".cpp"}


def find_project_files(project_dir: Path):
    vcxproj_list = list(project_dir.glob("*.vcxproj"))
    if not vcxproj_list:
        for sub in ("proj.win32",):
            vcxproj_list = list((project_dir / sub).glob("*.vcxproj"))
            if vcxproj_list:
                break
    if not vcxproj_list:
        raise FileNotFoundError("No .vcxproj found in project root or proj.win32/")
    vcxproj = vcxproj_list[0]
    filters = vcxproj.with_suffix(".vcxproj.filters")
    if not filters.exists():
        raise FileNotFoundError(f"Missing filters file: {filters}")
    return vcxproj, filters


def get_xml_namespace(xml_path: Path) -> str:
    raw = xml_path.read_text(encoding="utf-8-sig")
    m = re.search(r'<Project[^>]*\bxmlns="([^"]+)"', raw)
    return m.group(1) if m else "http://schemas.microsoft.com/developer/msbuild/2003"


def scan_classes(classes_dir: Path, vcxproj_dir: Path):
    headers = {}
    sources = {}
    for root, dirs, files in os.walk(classes_dir):
        dirs.sort()
        for fname in sorted(files):
            ext = Path(fname).suffix.lower()
            if ext not in HEADER_EXTS and ext not in SOURCE_EXTS:
                continue
            full_path = Path(root) / fname
            rel_to_proj = os.path.relpath(full_path, vcxproj_dir).replace("/", "\\")
            rel_to_classes = full_path.relative_to(classes_dir).parent
            if str(rel_to_classes) == ".":
                filter_name = "Classes"
            else:
                filter_name = "Classes\\" + str(rel_to_classes).replace("/", "\\")
            if ext in HEADER_EXTS:
                headers[rel_to_proj] = filter_name
            else:
                sources[rel_to_proj] = filter_name
    return headers, sources


def is_classes_path(include_attr: str) -> bool:
    norm = include_attr.replace("/", "\\").lstrip(".\\")
    return norm.startswith("Classes\\") or norm == "Classes"


def format_xml(elem: ET.Element, level: int = 0):
    indent = "\r\n" + ("  " * level)
    if len(elem):
        if not elem.text or not elem.text.strip():
            elem.text = indent + "  "
        for child in elem:
            format_xml(child, level + 1)
        if not child.tail or not child.tail.strip():
            child.tail = indent
    if level and (not elem.tail or not elem.tail.strip()):
        elem.tail = indent


def write_xml_crlf(tree: ET.ElementTree, path: Path, ns: str):
    ET.register_namespace("", ns)
    root = tree.getroot()
    format_xml(root)
    xml_bytes = ET.tostring(root, encoding="utf-8", xml_declaration=True)
    text = xml_bytes.decode("utf-8")
    # Strip any ElementTree auto-generated ns0:/ns1: prefixes and duplicate xmlns:ns* declarations
    text = re.sub(r'\s+xmlns:ns\d+="[^"]*"', "", text)
    text = re.sub(r'<(/?)ns\d+:', r'<\1', text)
    text = text.replace("\r\n", "\n").replace("\n", "\r\n") + "\r\n"
    path.write_bytes(text.encode("utf-8-sig"))

def sync_vcxproj(vcxproj: Path, headers: dict, sources: dict) -> tuple[int, int]:
    ns = get_xml_namespace(vcxproj)
    ET.register_namespace("", ns)
    tree = ET.parse(vcxproj)
    root = tree.getroot()
    added, removed = 0, 0

    for tag, expected in (("ClInclude", headers), ("ClCompile", sources)):
        existing = {}
        target_group = None
        for group in root.findall(f"{{{ns}}}ItemGroup"):
            items = group.findall(f"{{{ns}}}{tag}")
            if items:
                target_group = group
                for item in items:
                    inc = item.attrib.get("Include", "")
                    if is_classes_path(inc):
                        existing[inc] = (group, item)

        for inc, (group, item) in list(existing.items()):
            if inc not in expected:
                group.remove(item)
                removed += 1

        if target_group is None:
            target_group = ET.SubElement(root, f"{{{ns}}}ItemGroup")

        for inc in sorted(expected.keys()):
            if inc not in existing:
                ET.SubElement(target_group, f"{{{ns}}}{tag}", {"Include": inc})
                added += 1

        non_classes = [el for el in list(target_group) if not is_classes_path(el.attrib.get("Include", ""))]
        classes_els = sorted(
            [el for el in list(target_group) if is_classes_path(el.attrib.get("Include", ""))],
            key=lambda e: e.attrib.get("Include", "").lower(),
        )
        target_group[:] = non_classes + classes_els

    if added or removed:
        write_xml_crlf(tree, vcxproj, ns)
    return added, removed


def sync_filters(filters: Path, headers: dict, sources: dict) -> bool:
    ns = get_xml_namespace(filters)
    ET.register_namespace("", ns)
    tree = ET.parse(filters)
    root = tree.getroot()
    changed = False

    required_filters = set()
    for f in list(headers.values()) + list(sources.values()):
        parts = f.split("\\")
        for i in range(1, len(parts) + 1):
            required_filters.add("\\".join(parts[:i]))

    filter_group = None
    existing_filters = set()
    for group in root.findall(f"{{{ns}}}ItemGroup"):
        f_items = group.findall(f"{{{ns}}}Filter")
        if f_items:
            filter_group = group
            for item in f_items:
                inc = item.attrib.get("Include", "")
                if is_classes_path(inc):
                    if inc not in required_filters:
                        group.remove(item)
                        changed = True
                    else:
                        existing_filters.add(inc)

    if filter_group is None:
        filter_group = ET.SubElement(root, f"{{{ns}}}ItemGroup")

    for req in sorted(required_filters):
        if req not in existing_filters:
            f_el = ET.SubElement(filter_group, f"{{{ns}}}Filter", {"Include": req})
            uid_el = ET.SubElement(f_el, f"{{{ns}}}UniqueIdentifier")
            uid_el.text = "{" + str(uuid.uuid4()) + "}"
            changed = True

    for tag, expected in (("ClInclude", headers), ("ClCompile", sources)):
        target_group = None
        existing = {}
        for group in root.findall(f"{{{ns}}}ItemGroup"):
            items = group.findall(f"{{{ns}}}{tag}")
            if items:
                target_group = group
                for item in items:
                    inc = item.attrib.get("Include", "")
                    if is_classes_path(inc):
                        existing[inc] = (group, item)

        for inc, (group, item) in list(existing.items()):
            if inc not in expected:
                group.remove(item)
                changed = True

        if target_group is None:
            target_group = ET.SubElement(root, f"{{{ns}}}ItemGroup")

        for inc in sorted(expected.keys()):
            want_filter = expected[inc]
            if inc not in existing:
                el = ET.SubElement(target_group, f"{{{ns}}}{tag}", {"Include": inc})
                f_child = ET.SubElement(el, f"{{{ns}}}Filter")
                f_child.text = want_filter
                changed = True
            else:
                _, el = existing[inc]
                f_child = el.find(f"{{{ns}}}Filter")
                if f_child is None:
                    f_child = ET.SubElement(el, f"{{{ns}}}Filter")
                    f_child.text = want_filter
                    changed = True
                elif f_child.text != want_filter:
                    f_child.text = want_filter
                    changed = True

        non_classes = [el for el in list(target_group) if not is_classes_path(el.attrib.get("Include", ""))]
        classes_els = sorted(
            [el for el in list(target_group) if is_classes_path(el.attrib.get("Include", ""))],
            key=lambda e: e.attrib.get("Include", "").lower(),
        )
        target_group[:] = non_classes + classes_els

    if changed:
        write_xml_crlf(tree, filters, ns)
    return changed


def main():
    project_dir = Path(__file__).resolve().parent.parent
    classes_dir = project_dir / "Classes"
    if not classes_dir.is_dir():
        print(f"ERROR: Classes directory not found at {classes_dir}", file=sys.stderr)
        sys.exit(1)

    vcxproj, filters = find_project_files(project_dir)
    headers, sources = scan_classes(classes_dir, vcxproj.parent)
    added, removed = sync_vcxproj(vcxproj, headers, sources)
    filters_changed = sync_filters(filters, headers, sources)

    if added or removed or filters_changed:
        print(f"SYNCED {vcxproj.name}: +{added} / -{removed} files (headers={len(headers)}, sources={len(sources)})")
    else:
        print(f"OK {vcxproj.name}: up to date (headers={len(headers)}, sources={len(sources)})")


if __name__ == "__main__":
    main()
