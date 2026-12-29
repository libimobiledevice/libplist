#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <plist/plist.h>

static int parse_xml_real(const char *content, double *val)
{
	char xml[256];
	plist_t node = NULL;
	snprintf(xml, sizeof(xml), "<plist version=\"1.0\"><real>%s</real></plist>", content);
	plist_err_t err = plist_from_xml(xml, (uint32_t)strlen(xml), &node);
	if (err == PLIST_ERR_SUCCESS) {
		plist_get_real_val(node, val);
	}
	plist_free(node);
	return err;
}

int main(void)
{
	/* locales that use a decimal comma, whichever is installed */
	const char *locales[] = { "de_DE.UTF-8", "de_DE", "fr_FR.UTF-8", "fr_FR", "de_DE.ISO8859-1", "nl_NL.UTF-8", NULL };
	int i;
	int err = 0;
	char *buf = NULL;
	uint32_t len = 0;
	double val = 0;
	plist_t node;

	for (i = 0; locales[i]; i++) {
		if (setlocale(LC_ALL, locales[i])) {
			break;
		}
	}
	if (!locales[i]) {
		printf("SKIP: no locale with a decimal comma available\n");
		return EXIT_SUCCESS;
	}
	printf("using locale %s\n", locales[i]);

	if (parse_xml_real("1.5", &val) != PLIST_ERR_SUCCESS || val != 1.5) {
		printf("ERROR: could not parse <real>1.5</real>\n");
		err++;
	}
	if (parse_xml_real("-1.25E2", &val) != PLIST_ERR_SUCCESS || val != -125.0) {
		printf("ERROR: could not parse <real>-1.25E2</real>\n");
		err++;
	}
	if (parse_xml_real("1,5", &val) == PLIST_ERR_SUCCESS) {
		printf("ERROR: <real>1,5</real> was accepted\n");
		err++;
	}

	/* an integer part above UINT64_MAX is parsed with the strtod() code path */
	const char *json = "[12345678901234567890123.5]";
	node = NULL;
	if (plist_from_json(json, (uint32_t)strlen(json), &node) != PLIST_ERR_SUCCESS) {
		printf("ERROR: could not parse large JSON real\n");
		err++;
	} else {
		val = 0;
		plist_get_real_val(plist_array_get_item(node, 0), &val);
		if (val < 1.2345e22 || val > 1.2346e22) {
			printf("ERROR: wrong value for large JSON real\n");
			err++;
		}
	}
	plist_free(node);

	node = plist_new_array();
	plist_array_append_item(node, plist_new_real(2.5));
	plist_to_xml(node, &buf, &len);
	if (!buf || !strstr(buf, "<real>2.5</real>")) {
		printf("ERROR: real was not written with a decimal point\n");
		err++;
	}
	plist_mem_free(buf);
	buf = NULL;
	plist_to_json(node, &buf, &len, 0);
	if (!buf || strcmp(buf, "[2.5]") != 0) {
		printf("ERROR: JSON real was not written with a decimal point\n");
		err++;
	}
	plist_mem_free(buf);
	plist_free(node);

	return err ? EXIT_FAILURE : EXIT_SUCCESS;
}
