<?php

/**
 * @file
 * Data preparation and export functions for Theme Setup Builder.
 */

/**
 * Exports an active CMI configuration object to JSON.
 */
function theme_setup_builder_export_config($config_name, $directory) {
  $config = config($config_name);
  $data = $config->getOriginal();

  if (empty($data)) {
    return FALSE;
  }

  $json = backdrop_json_encode($data, TRUE);

  if ($json === FALSE) {
    return FALSE;
  }

  $destination = $directory . '/' . $config_name . '.json';

  if (file_unmanaged_save_data(
    $json,
    $destination,
    FILE_EXISTS_REPLACE
  ) === FALSE) {
    backdrop_set_message(t('Unable to export configuration @config.', array(
      '@config' => $config_name,
    )), 'warning', FALSE);

    return FALSE;
  }

return TRUE;
}

/**
 * Writes data as a JSON file in the requested directory.
 */
function theme_setup_builder_write_json($data, $directory, $filename, $messages) {
  if (!file_prepare_directory($directory, FILE_CREATE_DIRECTORY)) {
    backdrop_set_message($messages['directory'], 'error');
    return FALSE;
  }

  $json = backdrop_json_encode($data, TRUE);

  if ($json === FALSE) {
    backdrop_set_message($messages['encode'], 'error');
    return FALSE;
  }

  if (file_unmanaged_save_data(
    $json,
    $directory . '/' . $filename,
    FILE_EXISTS_REPLACE
  ) === FALSE) {
    backdrop_set_message($messages['save'], 'error');
    return FALSE;
  }

  return TRUE;
}

/**
 * Exports selected field definitions and field instances.
 */
function theme_setup_builder_export_fields(&$form_state) {
  $directory = 'public://theme_setup_builder/settings-content/fields';

  if (!file_prepare_directory($directory, FILE_CREATE_DIRECTORY)) {
    backdrop_set_message(t('Unable to prepare the fields export directory.'), 'error');
    return;
  }

  $instances = field_info_instances();
  $exported_fields = array();

  $field_count = 0;
  $instance_count = 0;

  foreach ($instances as $entity_type => $entity_bundles) {
    if (empty($form_state['values'][$entity_type])) {
      continue;
    }

    foreach ($entity_bundles as $bundle_name => $bundle_instances) {
      if (empty($form_state['values'][$entity_type][$bundle_name]['fields'])) {
        continue;
      }

      $selected = array_filter(
        $form_state['values'][$entity_type][$bundle_name]['fields']
      );

      foreach ($selected as $field_name) {
        // Make sure the selected field belongs to this bundle.
        if (!isset($bundle_instances[$field_name])) {
          continue;
        }

        // Export the field definition only once.
        if (!isset($exported_fields[$field_name])) {
          $config_name = 'field.field.' . $field_name;

          if (!theme_setup_builder_export_config($config_name, $directory)) {
            continue;
          }

          $exported_fields[$field_name] = TRUE;
          $field_count++;
        }

        // Export the instance for this entity type and bundle.
        $config_name = 'field.instance.'
          . $entity_type . '.'
          . $bundle_name . '.'
          . $field_name;

        if (theme_setup_builder_export_config($config_name, $directory)) {
          $instance_count++;
        }
      }
    }
  }

  if (!$field_count && !$instance_count) {
    backdrop_set_message(t('Please select at least one field.'), 'warning');
    return;
  }

  backdrop_set_message(t('Exported @fields field definitions and @instances field instances.', array(
    '@fields' => $field_count,
    '@instances' => $instance_count,
  )));
}

/**
 * Exports selected required modules to modules.json.
 */
function theme_setup_builder_export_modules(&$form_state) {
  $selected = !empty($form_state['values']['modules'])
    ? array_filter($form_state['values']['modules'])
    : array();

  $directory = 'public://theme_setup_builder/settings-content/modules';

  $data = array(
    'modules' => array_values($selected),
  );

  if (!theme_setup_builder_write_json($data, $directory, 'modules.json', array(
    'directory' => t('Unable to prepare the modules export directory.'),
    'encode' => t('Unable to encode the selected modules.'),
    'save' => t('Unable to export modules.json.'),
  ))) {
    return;
  }

  backdrop_set_message(t('Exported @count required modules to modules.json.', array(
    '@count' => count($selected),
  )));
}

/**
 * Exports selected menu links to links.json.
 */
function theme_setup_builder_export_menu_links(&$form_state) {
  if (empty($form_state['values']['menus'])) {
    backdrop_set_message(t('Please select at least one menu link.'), 'warning');
    return;
  }

  $links = array();

  foreach ($form_state['values']['menus'] as $menu_name => $menu_values) {
    if (empty($menu_values['links'])) {
      continue;
    }

    $selected = array_filter($menu_values['links']);

    foreach ($selected as $mlid) {
      $link = menu_link_load($mlid);

      if (empty($link) || $link['menu_name'] !== $menu_name) {
        backdrop_set_message(t('Unable to export menu link @mlid from menu @menu.', array(
          '@mlid' => $mlid,
          '@menu' => $menu_name,
        )), 'warning', FALSE);

        continue;
      }

      $path = $link['link_path'];

      if (!url_is_external($path) && $path !== '<front>') {
        $path = backdrop_get_path_alias($path);
      }

      $item = array(
        'menu' => $menu_name,
        'title' => $link['link_title'],
        'path' => $path,
        'weight' => (int) $link['weight'],
        'expanded' => !empty($link['expanded']),
        'hidden' => !empty($link['hidden']),
      );

        // Add the parent title for child links.
        if (!empty($link['plid'])) {
          $parent = menu_link_load($link['plid']);

          if (!empty($parent['link_title'])) {
            $item['parent'] = $parent['link_title'];
          }
          else {
            backdrop_set_message(t('Unable to resolve the parent of menu link @mlid.', array(
              '@mlid' => $mlid,
            )), 'warning', FALSE);
          }
        }

      $links[] = $item;
    }
  }

  if (empty($links)) {
    backdrop_set_message(t('No menu links were exported.'), 'warning', FALSE);
    return;
  }

  $directory = 'public://theme_setup_builder/settings-content/menu';

  $data = array(
    'links' => $links,
  );

  if (!theme_setup_builder_write_json($data, $directory, 'links.json', array(
    'directory' => t('Unable to prepare the menu export directory.'),
    'encode' => t('Unable to encode the selected menu links.'),
    'save' => t('Unable to export links.json.'),
  ))) {
    return;
  }

  backdrop_set_message(t('Exported @count menu links to links.json.', array(
    '@count' => count($links),
  )));
}

/**
 * Exports selected taxonomy terms to terms.json.
 */
function theme_setup_builder_export_taxonomy_terms(&$form_state) {
  if (empty($form_state['values']['vocabularies'])) {
    backdrop_set_message(t('Please select at least one taxonomy term.'), 'warning');
    return;
  }

  $terms = array();

  foreach ($form_state['values']['vocabularies'] as $vocabulary_name => $values) {
    if (empty($values['terms'])) {
      continue;
    }

    $selected = array_filter($values['terms']);

    foreach ($selected as $tid) {
      $term = taxonomy_term_load($tid);

      if (empty($term) || $term->vocabulary !== $vocabulary_name) {
        backdrop_set_message(t('Unable to export taxonomy term @tid from vocabulary @vocabulary.', array(
          '@tid' => $tid,
          '@vocabulary' => $vocabulary_name,
        )), 'warning', FALSE);

        continue;
      }

      $item = array(
        'vocabulary' => $vocabulary_name,
        'name' => $term->name,
        'description' => !empty($term->description) ? $term->description : '',
        'weight' => isset($term->weight) ? (int) $term->weight : 0,
      );

      // Export the term URL alias when available.
      $alias = backdrop_get_path_alias('taxonomy/term/' . $term->tid);

      if ($alias !== 'taxonomy/term/' . $term->tid) {
        $item['path'] = $alias;
      }

        // Add the parent term name for child terms.
        $parents = taxonomy_term_load_parents($term->tid);

        if (!empty($parents)) {
        $parent = reset($parents);

        if (!empty($parent->name)) {
            $item['parent'] = $parent->name;
        }
        }
      $terms[] = $item;
    }
  }

  if (empty($terms)) {
  backdrop_set_message(t('No taxonomy terms were exported.'), 'warning', FALSE);
   return;
  }

  $directory = 'public://theme_setup_builder/settings-content/taxonomy';

  $data = array(
    'terms' => $terms,
  );

  if (!theme_setup_builder_write_json($data, $directory, 'terms.json', array(
    'directory' => t('Unable to prepare the taxonomy export directory.'),
    'encode' => t('Unable to encode the selected taxonomy terms.'),
    'save' => t('Unable to export terms.json.'),
  ))) {
    return;
  }

  backdrop_set_message(t('Exported @count taxonomy terms to terms.json.', array(
    '@count' => count($terms),
  )));
}

/**
 * Prepares a field value for Theme Setup content export.
 */
function theme_setup_builder_prepare_field($field_name, $items) {
  if (empty($items)) {
    return NULL;
  }

  $field = field_info_field($field_name);

  if (!$field) {
    backdrop_set_message(t('Unable to load field @field.', array(
      '@field' => $field_name,
    )), 'warning', FALSE);

    return NULL;
  }

  $type = $field['type'];

  // Theme Setup resolves entity references to nodes only.
  if ($type === 'entityreference' &&
      (!isset($field['settings']['target_type']) ||
      $field['settings']['target_type'] !== 'node')) {
    backdrop_set_message(t('Unable to export field @field: only node entity references are supported.', array(
      '@field' => $field_name,
    )), 'warning', FALSE);
    return NULL;
  }

  $values = array();

  foreach ($items as $item) {
    switch ($type) {
    case 'text':
    case 'text_long':
    case 'text_with_summary':
        $value = isset($item['value']) ? $item['value'] : '';
        $text = array('value' => $value);
        if (isset($item['format'])) {
          $text['format'] = $item['format'];
        }
        if (isset($item['summary'])) {
          $text['summary'] = $item['summary'];
        }
        $values[] = count($text) > 1 ? $text : $value;
        break;

    case 'number_integer':
        $values[] = isset($item['value']) ? (int) $item['value'] : 0;
        break;

    case 'number_decimal':
        // Preserve decimal precision without converting to a binary float.
        $values[] = isset($item['value']) ? (string) $item['value'] : '0';
        break;

    case 'number_float':
        $values[] = isset($item['value']) ? (float) $item['value'] : 0;
        break;

    case 'list_boolean':
        $values[] = !empty($item['value']) ? 1 : 0;
        break;

    case 'list_integer':
        $values[] = isset($item['value']) ? (int) $item['value'] : 0;
        break;

    case 'list_float':
        $values[] = isset($item['value']) ? (float) $item['value'] : 0;
        break;

    case 'list_text':
        $values[] = isset($item['value']) ? $item['value'] : '';
        break;

      case 'taxonomy_term_reference':
        if (empty($item['tid'])) {
          continue 2;
        }

        $term = taxonomy_term_load($item['tid']);

        if (!$term) {
          backdrop_set_message(t('Unable to load taxonomy term @tid for field @field.', array(
            '@tid' => $item['tid'],
            '@field' => $field_name,
          )), 'warning', FALSE);

          continue 2;
        }

        $values[] = array(
          'vocabulary' => $term->vocabulary,
          'name' => $term->name,
        );
        break;

      case 'entityreference':
        if (empty($item['target_id'])) {
          continue 2;
        }

        $referenced = node_load($item['target_id']);

        if (!$referenced) {
          backdrop_set_message(t('Unable to load referenced content @nid for field @field.', array(
            '@nid' => $item['target_id'],
            '@field' => $field_name,
          )), 'warning', FALSE);

          continue 2;
        }

        $values[] = array(
          'type' => $referenced->type,
          'title' => $referenced->title,
        );
        break;

      case 'image':
      case 'file':
        if (empty($item['fid'])) {
          continue 2;
        }

        $file = file_load($item['fid']);

        if (!$file) {
          backdrop_set_message(t('Unable to load file @fid for field @field.', array(
            '@fid' => $item['fid'],
            '@field' => $field_name,
          )), 'warning', FALSE);

          continue 2;
        }

        $filename = theme_setup_builder_export_file($file);

        if ($filename === FALSE) {
          backdrop_set_message(t('Unable to export file @filename for field @field.', array(
            '@filename' => backdrop_basename($file->uri),
            '@field' => $field_name,
          )), 'warning', FALSE);

          continue 2;
        }

        $values[] = $filename;
        break;

      default:
        $values[] = $item;
        break;
    }
  }

  if (empty($values)) {
    return NULL;
  }

  return count($values) === 1 ? reset($values) : $values;
}

/**
 * Exports selected sample content.
 */
function theme_setup_builder_export_content(&$form_state) {
  if (empty($form_state['values']['types'])) {
    backdrop_set_message(t('Please select at least one content item.'), 'warning');
    return;
  }

  $content = array();

  foreach ($form_state['values']['types'] as $type_name => $values) {
    if (empty($values['nodes'])) {
      continue;
    }

    $selected = array_filter($values['nodes']);

    if (empty($selected)) {
      continue;
    }

    // Load selected content in a single batch.
    $nodes = node_load_multiple(array_values($selected));

    foreach ($selected as $nid) {
      $node = isset($nodes[$nid]) ? $nodes[$nid] : NULL;

      if (!$node || $node->type !== $type_name) {
        backdrop_set_message(t('Unable to export content @nid of type @type.', array(
          '@nid' => $nid,
          '@type' => $type_name,
        )), 'warning', FALSE);

        continue;
      }

      $item = array(
        'type' => $node->type,
        'title' => $node->title,
        'path' => '',
        'status' => (int) $node->status,
        'promote' => (int) $node->promote,
        'sticky' => (int) $node->sticky,
      );

      // Export the URL alias when available.
      $alias = backdrop_get_path_alias('node/' . $node->nid);

      if ($alias !== 'node/' . $node->nid) {
        $item['path'] = $alias;
      }

      // Export body.
      $body_items = field_get_items('node', $node, 'body', LANGUAGE_NONE);

      if (!empty($body_items[0])) {
        $body = $body_items[0];

        $item['body'] = array(
          'value' => isset($body['value']) ? $body['value'] : '',
          'format' => isset($body['format']) ? $body['format'] : NULL,
          'summary' => isset($body['summary']) ? $body['summary'] : '',
        );
      }

      // Export fields.
      $fields = field_info_instances('node', $node->type);

      foreach ($fields as $field_name => $instance) {
        if ($field_name === 'body') {
          continue;
        }

        $field_items = field_get_items(
          'node',
          $node,
          $field_name,
          LANGUAGE_NONE
        );

        if (empty($field_items)) {
          continue;
        }

        $value = theme_setup_builder_prepare_field(
          $field_name,
          $field_items
        );

        if ($value !== NULL) {
          $item['fields'][$field_name] = $value;
        }
      }

      $content[] = $item;
    }
  }

  if (empty($content)) {
    backdrop_set_message(t('No content items were exported.'), 'warning', FALSE);
    return;
  }

  $directory = 'public://theme_setup_builder/settings-content/content';

  $data = array(
    'content' => $content,
  );

  if (!theme_setup_builder_write_json($data, $directory, 'content.json', array(
    'directory' => t('Unable to prepare the content export directory.'),
    'encode' => t('Unable to encode the selected content.'),
    'save' => t('Unable to export content.json.'),
  ))) {
    return;
  }

  backdrop_set_message(t('Exported @count content items to content.json.', array(
    '@count' => count($content),
  )));
}

function theme_setup_builder_export_file($file) {
  static $exported_files = array();
  static $directory_ready = FALSE;

  if (!empty($file->fid) && isset($exported_files[$file->fid])) {
    return $exported_files[$file->fid];
  }

  if (empty($file->uri) || !file_exists($file->uri)) {
    return FALSE;
  }

  $directory = 'public://theme_setup_builder/settings-content/files';

  if (!$directory_ready) {
    if (!file_prepare_directory($directory, FILE_CREATE_DIRECTORY)) {
      return FALSE;
    }
    $directory_ready = TRUE;
  }

  $filename = $file->fid . '_' . backdrop_basename($file->uri);

  // Ensure compatibility with Theme Setup file import.
  if (!preg_match('/^[a-zA-Z0-9_.-]+$/D', $filename)) {
    return FALSE;
  }

  // Reject unsafe file extensions.
  $parts = explode('.', strtolower($filename));
  array_shift($parts);

  if (array_intersect($parts, file_unsafe_extensions())) {
    return FALSE;
  }

  $destination = $directory . '/' . $filename;

  $success = file_unmanaged_copy(
    $file->uri,
    $destination,
    FILE_EXISTS_REPLACE
  ) !== FALSE;

  if ($success) {
  $exported_files[$file->fid] = $filename;
  return $filename;
  }

  return FALSE;
}
