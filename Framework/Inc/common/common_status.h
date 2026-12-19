/**
 * @file    common_status.h
 * @brief   Framework-wide status type and values.
 * @ingroup common_core
 *
 * Every framework layer returns and consumes FW_Status_t for fallible
 * operations. Vendor status values stay at the platform boundary and are
 * translated to this type.
 */

#ifndef COMMON_STATUS_H
#define COMMON_STATUS_H

/**
 * @brief Portable result status returned by framework operations.
 */
typedef enum
{
	FW_STATUS_OK			= 0,	/**< Operation completed. */
	FW_STATUS_ERROR			= 1,	/**< Failure without a more specific status. */
	FW_STATUS_INVALID_PARAM	= 2,	/**< Invalid argument at the API boundary. */
	FW_STATUS_NOT_SUPPORTED	= 3,	/**< Valid request, unsupported by this target. */
	FW_STATUS_BUSY			= 4,	/**< Resource busy; a later retry may succeed. */
	FW_STATUS_TIMEOUT		= 5 /**< Operation exceeded its timeout. */
} FW_Status_t;

#endif /* COMMON_STATUS_H */
