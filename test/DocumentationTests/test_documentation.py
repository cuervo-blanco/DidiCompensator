import importlib.util
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location(
    "docs_check", ROOT / "scripts/check_developer_docs.py"
)
CHECK = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CHECK)
SITE_SPEC = importlib.util.spec_from_file_location(
    "docs_site", ROOT / "scripts/prepare_developer_site.py"
)
SITE = importlib.util.module_from_spec(SITE_SPEC)
SITE_SPEC.loader.exec_module(SITE)


class DocumentationTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        (self.root / "diagrams").mkdir()
        (self.root / "page.md").write_text('@dotfile example.dot "Example"')
        (self.root / "diagrams/example.dot").write_text("digraph Example { a -> b; }")
        (self.root / "index.html").write_text('<a href="md_page.html#here">Read</a>')
        (self.root / "md_page.html").write_text(
            '<h1 id="here">Example</h1><img src="graph.svg">'
        )
        (self.root / "graph.svg").write_text(
            '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100">'
            '<g class="graph"><title>Example</title><text>A</text></g></svg>'
        )

    def test_project_diagram_references_exist(self):
        self.assertGreaterEqual(len(CHECK.diagram_inputs(ROOT / "docs")), 8)

    def test_valid_site(self):
        self.assertEqual(
            CHECK.check_site(self.root, CHECK.diagram_inputs(self.root)), 2
        )

    def test_missing_diagram_fails(self):
        (self.root / "diagrams/example.dot").unlink()
        with self.assertRaisesRegex(ValueError, "Missing"):
            CHECK.diagram_inputs(self.root)

    def test_missing_image_fails(self):
        (self.root / "graph.svg").unlink()
        with self.assertRaisesRegex(ValueError, "missing local file"):
            CHECK.check_site(self.root, CHECK.diagram_inputs(self.root))

    def test_missing_anchor_fails(self):
        (self.root / "index.html").write_text('<a href="md_page.html#missing">Read</a>')
        with self.assertRaisesRegex(ValueError, "missing anchor"):
            CHECK.check_site(self.root, CHECK.diagram_inputs(self.root))

    def test_absent_graph_render_fails(self):
        (self.root / "graph.svg").write_text(
            '<svg xmlns="http://www.w3.org/2000/svg"/>'
        )
        with self.assertRaisesRegex(ValueError, "did not produce a labeled SVG"):
            CHECK.check_site(self.root, CHECK.diagram_inputs(self.root))

    def test_external_links_are_not_fetched(self):
        (self.root / "index.html").write_text(
            '<a href="https://example.invalid/">External</a>'
        )
        self.assertEqual(
            CHECK.check_site(self.root, CHECK.diagram_inputs(self.root)), 2
        )


class DiagramRenderingTests(unittest.TestCase):
    def test_diagrams_become_linked_accessible_images(self):
        markup = '<iframe src="dot_example.svg" width="1200" height="400">Fallback</iframe><div class="caption">Owns &amp; borrows</div>'
        result = SITE.responsive_diagrams(markup)
        self.assertNotIn("iframe", result)
        self.assertIn('href="dot_example.svg"', result)
        self.assertIn('alt="Owns &amp; borrows"', result)
        self.assertIn('width="1200" height="400"', result)
        self.assertEqual(SITE.responsive_diagrams(result), result)

    def test_unrelated_frames_are_not_rewritten(self):
        markup = '<iframe src="example.html">Fallback</iframe><div class="caption">Example</div>'
        self.assertEqual(SITE.responsive_diagrams(markup), markup)


if __name__ == "__main__":
    unittest.main()
