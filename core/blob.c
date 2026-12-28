#include <drivers/acpm/acpm_layout.h>
#include <core/blob.h>
#include <drivers/ect/ect_layout.h>

uint64_t blob_framework_size(void)
{
	return (uint64_t)(_binary_blobs_acpm_framework_bin_end - _binary_blobs_acpm_framework_bin_start);
}

uint64_t blob_plugins_size(void)
{
	return (uint64_t)(_binary_blobs_acpm_plugins_bin_end - _binary_blobs_acpm_plugins_bin_start);
}

uint64_t blob_ect_size(void)
{
	return (uint64_t)(_binary_blobs_ect_bin_end - _binary_blobs_ect_bin_start);
}

uint64_t blob_acpm_debug_core_size(void)
{
	return (uint64_t)(_binary_blobs_acpm_debug_core_bin_end - _binary_blobs_acpm_debug_core_bin_start);
}

int blob_validate_all(void)
{
	return blob_framework_size() == ACPM_FRAMEWORK_SIZE && blob_plugins_size() == ACPM_PLUGIN_SIZE && blob_ect_size() == ECT_SIZE && blob_acpm_debug_core_size() == ACPM_DEBUG_CORE_SIZE;
}
